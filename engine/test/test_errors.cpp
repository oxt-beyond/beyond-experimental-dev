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

// OXT-Beyond: the lists of what is wrong (mcerror.h), and what becomes of an
// error that no script caught (uncaughterror.h). What a script gets from an error
// is in tests/lcs/core/execution/errors.livecodescript.

#include "gtest/gtest.h"

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "osspec.h"

#include "globals.h"
#include "scriptresult.h"
#include "mcerror.h"
#include "object.h"
#include "param.h"
#include "startup.h"
#include "system.h"
#include "uidc.h"
#include "uncaughterror.h"
#include "undolst.h"
#include "util.h"
#include "variable.h"

#include <ctype.h>

#include <algorithm>
#include <string>
#include <vector>

namespace
{

std::string text_of(MCStringRef p_string)
{
	MCAutoMallocPointer<char> t_text;
	EXPECT_TRUE(MCStringConvertToCString(p_string, &t_text));
	return *t_text;
}

std::string text_of(MCError& p_error)
{
	MCAutoStringRef t_text;
	EXPECT_TRUE(p_error.copyasstringref(&t_text));
	return text_of(*t_text);
}

typedef std::vector<std::string> Log;

// An object that writes down what it is told
class Listener : public MCObject
{
public:
	Listener(MCNameRef p_name, Log& p_log)
		: m_log(p_log)
	{
		setname(p_name);
	}

	bool visit_self(MCObjectVisitor *) override
	{
		return true;
	}

	void timer(MCNameRef p_message, MCParameter *p_parameters) override
	{
		std::string t_line = text_of(MCNameGetString(getname())) + ": " + text_of(MCNameGetString(p_message));
		for (MCParameter *t_parameter = p_parameters; t_parameter != nullptr; t_parameter = t_parameter->getnext())
			t_line += " [" + text_of(static_cast<MCStringRef>(t_parameter->getvalueref_argument())) + "]";
		m_log.push_back(t_line);
	}

private:
	Log& m_log;
};

class errors : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(MCInitialize());

		// The parts of a running engine that an object, an error and the
		// pending messages reach
		if (MCsystem == nil)
			MCS_preinit();
#if defined(_MACOSX)
		// (an engine on a Mac makes this when it starts. The name of an object
		// without an owner needs it.)
		static uint1 s_upper[256];
		for (int i = 0; i < 256; i++)
			s_upper[i] = uint1(toupper(i));
		if (MCuppercasingtable == nullptr)
			MCuppercasingtable = s_upper;
#endif
		m_screen = MCscreen;
		m_undos = MCundos;
		m_execution = MCeerror;
		m_parsing = MCperror;
		m_has_ui = MCStartupHasUI();
		m_error_dialog = MCM_error_dialog;
		MCundos = new MCUndolist;
		ASSERT_TRUE(MCScriptResultInitialize());
		MCeerror = new MCError;
		MCperror = new MCError;
		MCStartupSetEnginePath(MCSTR("engine"));
		MCStartupSetHasUI(true);
		MCM_error_dialog = MCNAME("errorDialog");
		MCDeletedObjectsSetup();
		MCscreen = new MCUIDC;
		m_a = new Listener(MCNAME("a"), m_log);
		m_b = new Listener(MCNAME("b"), m_log);
	}

	void TearDown() override
	{
		delete m_a;
		delete m_b;
		MCerrorptr = nil;
		MCerrorlockptr = nil;
		MCDeletedObjectsTeardown();
		delete MCscreen;
		delete MCeerror;
		delete MCperror;
		MCScriptResultFinalize();
		delete MCundos;
		MCscreen = m_screen;
		MCundos = m_undos;
		MCeerror = m_execution;
		MCperror = m_parsing;
		MCStartupFinalize();
		MCStartupSetHasUI(m_has_ui);
		MCM_error_dialog = m_error_dialog;
		MCFinalize();
	}

	// What the objects have been told since the last time
	Log told(void)
	{
		// (a wait of no time handles one message)
		size_t t_count;
		do
		{
			t_count = m_log.size();
			MCscreen->wait(0, True, False);
		}
		while (m_log.size() > t_count);
		Log t_log;
		t_log.swap(m_log);
		return t_log;
	}

	Log m_log;
	Listener *m_a = nullptr;
	Listener *m_b = nullptr;

private:
	MCUIDC *m_screen;
	MCUndolist *m_undos;
	MCError *m_execution;
	MCError *m_parsing;
	bool m_has_ui;
	MCNameRef m_error_dialog;
};

} // namespace

TEST_F(errors, a_list_has_a_line_for_each_step)
{
	MCError t_error;
	EXPECT_TRUE(t_error.isclear());
	t_error.add(153, 2, 5);
	t_error.add(223, 2, 1);
	t_error.add(241, 2, 1, MCNAME("x"));
	t_error.add(353, 0, 0, "button \"a\"");
	EXPECT_EQ(text_of(t_error), "153,2,5\n223,2,1\n241,2,1,x\n353,0,0,button \"a\"");
	EXPECT_FALSE(t_error.isempty());
	EXPECT_FALSE(t_error.isclear());
}

TEST_F(errors, its_place_is_that_of_the_first_step_that_has_one)
{
	MCError t_error;
	uint2 t_line, t_column;
	t_error.add(77, 0, 0);
	t_error.geterrorloc(t_line, t_column);
	EXPECT_EQ(t_line, 0);
	t_error.add(153, 7, 3);
	t_error.add(241, 9, 1);
	t_error.geterrorloc(t_line, t_column);
	EXPECT_EQ(t_line, 7);
	EXPECT_EQ(t_column, 3);
	t_error.clear();
	t_error.geterrorloc(t_line, t_column);
	EXPECT_EQ(t_line, 0);
	EXPECT_EQ(t_column, 0);
}

TEST_F(errors, its_owner_has_the_script_that_its_place_is_in)
{
	MCError t_error;
	EXPECT_EQ(t_error.geterrorowner(), nullptr);
	t_error.add(153, 7, 3);
	EXPECT_EQ(t_error.geterrorowner(), nullptr);
	t_error.adderrorowner(m_a->GetHandle());
	// (the one that called it)
	t_error.add(241, 9, 1);
	t_error.adderrorowner(m_b->GetHandle());
	EXPECT_EQ(t_error.geterrorowner(), m_a);

	MCError t_copy;
	t_copy.copyfrom(t_error);
	EXPECT_EQ(t_copy.geterrorowner(), m_a);

	// Another place is another's
	t_error.seterrorloc(3, 1);
	EXPECT_EQ(t_error.geterrorowner(), nullptr);
	t_error.adderrorowner(m_b->GetHandle());
	EXPECT_EQ(t_error.geterrorowner(), m_b);
	t_error.clear();
	EXPECT_EQ(t_error.geterrorowner(), nullptr);
}

TEST_F(errors, an_owner_that_is_no_more_is_none)
{
	MCError t_error;
	Listener *t_deleted = new Listener(MCNAME("c"), m_log);
	t_error.add(153, 7, 3);
	t_error.adderrorowner(t_deleted->GetHandle());
	delete t_deleted;
	EXPECT_EQ(t_error.geterrorowner(), nullptr);
	// ...and the one that called it does not have the line
	t_error.add(241, 9, 1);
	t_error.adderrorowner(m_a->GetHandle());
	EXPECT_EQ(t_error.geterrorowner(), nullptr);
}

TEST_F(errors, a_step_is_one_line)
{
	MCError t_error;
	t_error.add(161, 1, 1, "put (\nput 1");
	EXPECT_EQ(text_of(t_error), "161,1,1,put (");
}

TEST_F(errors, there_are_1025_lines_at_most)
{
	// (an error of a handler that calls itself without end)
	MCError t_error;
	for (int i = 0; i < 3000; i++)
		t_error.add(241, 1, 1);
	std::string t_text = text_of(t_error);
	EXPECT_EQ(std::count(t_text.begin(), t_text.end(), '\n'), 1024);
	t_error.clear();
	t_error.add(241, 1, 1);
	EXPECT_EQ(text_of(t_error), "241,1,1");
}

TEST_F(errors, nothing_is_added_while_errors_are_locked)
{
	// ("there is a", say, looks for something and wants no word of it)
	MCError t_error;
	MCerrorlock++;
	t_error.add(153, 2, 1);
	MCerrorlock--;
	EXPECT_TRUE(t_error.isclear());
	t_error.add(77, 3, 1);
	EXPECT_EQ(text_of(t_error), "77,3,1");
}

TEST_F(errors, nobody_owns_one_that_is_locked)
{
	MCError t_error;
	MCerrorlock++;
	t_error.add(153, 2, 1);
	t_error.adderrorowner(m_a->GetHandle());
	EXPECT_EQ(t_error.geterrorowner(), nullptr);
	// ...but a throw is written down all the same
	t_error.copystringref(MCSTR("mine"), True);
	t_error.adderrorowner(m_a->GetHandle());
	EXPECT_EQ(t_error.geterrorowner(), m_a);
	MCerrorlock--;
}

TEST_F(errors, what_is_thrown_stays_as_it_is)
{
	MCError t_error;
	t_error.copystringref(MCSTR("mine"), True);
	EXPECT_TRUE(t_error.isthrown());
	t_error.add(241, 2, 1);
	EXPECT_EQ(text_of(t_error), "mine");
	// "throw empty" too is an error
	t_error.copystringref(kMCEmptyString, True);
	EXPECT_TRUE(t_error.isempty());
	EXPECT_FALSE(t_error.isclear());
	t_error.clear();
	EXPECT_TRUE(t_error.isclear());
}

TEST_F(errors, a_copy_is_the_same_and_its_own)
{
	MCError t_error, t_copy;
	t_error.add(153, 2, 5);
	t_copy.copyfrom(t_error);
	t_error.add(241, 2, 1);
	EXPECT_EQ(text_of(t_copy), "153,2,5");
	uint2 t_line, t_column;
	t_copy.geterrorloc(t_line, t_column);
	EXPECT_EQ(t_line, 2);
	EXPECT_EQ(t_column, 5);
}

TEST_F(errors, the_object_goes_with_the_error)
{
	MCError t_other;
	MCerrorptr = m_a;
	t_other.clear();
	MCperror->clear();
	EXPECT_TRUE(MCerrorptr == m_a);
	MCeerror->clear();
	EXPECT_FALSE(MCerrorptr.IsValid());
}

// While the debugger has a script, and while a message that waited is handled, these are
// put aside. (An object that was deleted meanwhile was put back all the same)
TEST_F(errors, an_object_that_is_gone_does_not_come_back)
{
	MCerrorptr = m_a;
	MCerrorlockptr = m_b;
	{
		MCSaveprops t_props;
		MCU_saveprops(t_props);
		MCU_resetprops(False);
		EXPECT_FALSE(MCerrorlockptr.IsValid());
		MCU_restoreprops(t_props);
		EXPECT_TRUE(MCerrorptr == m_a);
		EXPECT_TRUE(MCerrorlockptr == m_b);
	}

	MCSaveprops t_props;
	MCU_saveprops(t_props);
	delete m_a;
	m_a = nullptr;
	delete m_b;
	m_b = nullptr;
	MCU_restoreprops(t_props);
	EXPECT_FALSE(MCerrorptr.IsValid());
	EXPECT_FALSE(MCerrorlockptr.IsValid());
}

TEST_F(errors, are_told_to_the_object_that_has_the_script)
{
	MCeerror->add(153, 2, 1);
	MCerrorptr = m_a;
	MCUncaughtErrorSendDialog(m_b);
	EXPECT_TRUE(MCeerror->isclear());
	EXPECT_FALSE(MCerrorptr.IsValid());
	EXPECT_EQ(told(), Log({"a: errorDialog [153,2,1]"}));

	// ...or to the one whose message it was
	MCeerror->add(153, 2, 1);
	MCUncaughtErrorSendDialog(m_b);
	EXPECT_EQ(told(), Log({"b: errorDialog [153,2,1]"}));
}

TEST_F(errors, of_a_text_that_does_not_compile_come_with_what_is_wrong_with_it)
{
	MCeerror->add(161, 2, 1, "put (");
	MCperror->add(114, 1, 5);
	MCerrorptr = m_a;
	MCUncaughtErrorSendDialog(m_b);
	EXPECT_TRUE(MCperror->isclear());
	EXPECT_EQ(told(), Log({"a: errorDialog [161,2,1,put (] [114,1,5\n1,0,0,the templateControl]"}));

	// (This ended the engine, when the object was not known)
	MCperror->add(114, 1, 5);
	MCUncaughtErrorSendDialog(m_b);
	EXPECT_EQ(told(), Log({"b: errorDialog [] [114,1,5\n1,0,0,the templateControl]"}));
}

TEST_F(errors, are_told_to_who_locked_the_error_dialogs)
{
	MCeerror->add(153, 2, 1);
	MCerrorptr = m_a;
	MCerrorlockptr = m_b;
	MCUncaughtErrorSendDialog(m_a);
	EXPECT_EQ(told(), Log({"b: errorDialog [153,2,1]"}));
}

TEST_F(errors, of_a_message_are_told_with_windows)
{
	MCeerror->add(153, 2, 1);
	MCUncaughtErrorOfMessage(m_a, false);
	EXPECT_TRUE(MCeerror->isclear());
	EXPECT_EQ(told(), Log({"a: errorDialog [153,2,1]"}));

	// ...but not if its sender does that
	MCeerror->add(153, 2, 1);
	MCUncaughtErrorOfMessage(m_a, true);
	EXPECT_EQ(told(), Log());
	EXPECT_EQ(text_of(*MCeerror), "153,2,1");
}

TEST_F(errors, of_a_message_are_written_without_windows)
{
	MCStartupSetHasUI(false);
	for (bool t_sender_tells : {false, true})
	{
		MCeerror->clear();
		MCeerror->add(153, 2, 7);
		testing::internal::CaptureStderr();
		MCUncaughtErrorOfMessage(m_a, t_sender_tells);
		EXPECT_EQ(testing::internal::GetCapturedStderr(),
		          "engine: Script execution error at line 2, column 7 in control \"a\"\n");
		EXPECT_EQ(told(), Log());
		EXPECT_EQ(text_of(*MCeerror), "153,2,7");
	}
}

TEST_F(errors, without_windows_name_the_object_that_has_the_script)
{
	MCStartupSetHasUI(false);
	MCeerror->add(153, 9, 1);
	MCeerror->adderrorowner(m_b->GetHandle());
	MCeerror->add(241, 2, 7);
	MCeerror->adderrorowner(m_a->GetHandle());
	testing::internal::CaptureStderr();
	MCUncaughtErrorOfMessage(m_a, false);
	EXPECT_EQ(testing::internal::GetCapturedStderr(),
	          "engine: Script execution error at line 9, column 1 in control \"b\"\n");
}

TEST_F(errors, without_windows_say_what_a_script_has_thrown)
{
	MCStartupSetHasUI(false);
	MCeerror->copystringref(MCSTR("mine"), True);
	MCeerror->seterrorloc(4, 2);
	testing::internal::CaptureStderr();
	MCUncaughtErrorOfMessage(m_a, false);
	// "throw empty"
	MCeerror->copystringref(kMCEmptyString, True);
	MCUncaughtErrorOfMessage(m_a, false);
	EXPECT_EQ(testing::internal::GetCapturedStderr(),
	          "engine: Script execution error at line 4, column 2 in control \"a\": mine\n"
	          "engine: Script execution error at line 4, column 2 in control \"a\"\n");
}

TEST_F(errors, of_a_script_that_does_not_compile_are_written_without_windows)
{
	testing::internal::CaptureStderr();
	MCUncaughtErrorOfScript(m_a, 5, 3);
	// Whoever locks errors looks for something, and wants no word of it
	MCStartupSetHasUI(false);
	MCerrorlock++;
	MCUncaughtErrorOfScript(m_a, 5, 3);
	MCerrorlock--;
	EXPECT_EQ(testing::internal::GetCapturedStderr(), "");

	testing::internal::CaptureStderr();
	MCUncaughtErrorOfScript(m_a, 5, 3);
	EXPECT_EQ(testing::internal::GetCapturedStderr(),
	          "engine: Script parsing error at line 5, column 3 in control \"a\"\n");
	EXPECT_EQ(told(), Log());
}

TEST_F(errors, of_a_message_that_was_sent_are_told)
{
	for (bool t_has_ui : {true, false})
	{
		MCStartupSetHasUI(t_has_ui);
		MCeerror->add(153, 2, 1);
		MCUncaughtErrorOfPendingMessage(m_a, MCNAME("x"));
		EXPECT_EQ(told(), Log({"a: errorDialog [153,2,1]"}));
		// "throw empty"
		MCeerror->copystringref(kMCEmptyString, True);
		MCUncaughtErrorOfPendingMessage(m_a, MCNAME("x"));
		EXPECT_EQ(told(), Log({"a: errorDialog []"}));
	}
}

TEST_F(errors, of_errorDialog_are_told_to_nobody)
{
	// That would never end
	MCeerror->add(153, 2, 1);
	MCperror->add(114, 1, 5);
	MCerrorptr = m_a;
	MCUncaughtErrorOfPendingMessage(m_a, MCNAME("ERRORDIALOG"));
	EXPECT_EQ(told(), Log());
	// ...and nothing of it is in the next
	EXPECT_TRUE(MCeerror->isclear());
	EXPECT_TRUE(MCperror->isclear());
	EXPECT_FALSE(MCerrorptr.IsValid());
}

TEST_F(errors, of_idle_are_told_once)
{
	// As a control's timer does it: with windows the message itself has told of it
	for (bool t_has_ui : {true, false})
	{
		MCStartupSetHasUI(t_has_ui);
		MCeerror->add(153, 2, 1);
		testing::internal::CaptureStderr();
		MCUncaughtErrorOfMessage(m_a, false);
		testing::internal::GetCapturedStderr();
		MCUncaughtErrorOfRepeatedMessage(m_a);
		EXPECT_EQ(told(), Log({"a: errorDialog [153,2,1]"}));
		EXPECT_TRUE(MCeerror->isclear());
	}
}
