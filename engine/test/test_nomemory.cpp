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

// OXT-Beyond: what a script is told when there is no memory left (nomemory.h)

#include "script_language.h"

#include <algorithm>
#include <string>
#include <thread>

#include "newobj.h"
#include "nomemory.h"
#include "statemnt.h"
#include "textwriter.h"

#if defined(__linux__) && !defined(__SANITIZE_ADDRESS__)
#define OXT_CAN_RUN_OUT_OF_MEMORY
#include <sys/resource.h>
#include <unistd.h>
#endif

namespace
{

// "beep" does what the test wants, and the rest is as ever
class Syntax : public OXTSyntaxFactory
{
public:
	void (*beep)(void) = nullptr;
	int beeps = 0;

	class Beep : public OXTStatement
	{
	public:
		Beep(Syntax& p_syntax)
			: m_syntax(p_syntax)
		{
		}

		void exec_ctxt(OXTExecContext&) override
		{
			m_syntax.beeps++;
			m_syntax.beep();
		}

	private:
		Syntax& m_syntax;
	};

	OXTStatement *NewStatement(int2 p_which) override
	{
		return p_which == S_BEEP ? new Beep(*this) : TestEngine::syntax()->NewStatement(p_which);
	}

	OXTExpression *NewFunction(int2 p_which) override
	{
		return TestEngine::syntax()->NewFunction(p_which);
	}

	OXTExpression *NewOperator(int2 p_which) override
	{
		return TestEngine::syntax()->NewOperator(p_which);
	}

	OXTExpression *NewChunk() override
	{
		return TestEngine::syntax()->NewChunk();
	}

	OXTExpression *NewProperty() override
	{
		return TestEngine::syntax()->NewProperty();
	}
};

class no_memory : public ScriptLanguage
{
protected:
	void SetUp() override
	{
		ScriptLanguage::SetUp();
		OXTSyntaxSetFactory(&m_syntax);
		OXTErrorReset();
		EXPECT_TRUE(OXTMemoryRecover());
	}

	void TearDown() override
	{
		// (what the test's factory compiled goes before it does)
		EXPECT_TRUE(m_object->compile(""));
		TestEngine::connect();
		OXTNoMemoryForget();
		ScriptLanguage::TearDown();
	}

	Syntax m_syntax;
};

// The number that an error of a script begins with
std::string number_of(const std::string& p_error)
{
	return p_error.substr(0, p_error.find(','));
}

const char kNoMemory[] = "error 1";

} // namespace

TEST_F(no_memory, the_script_is_told_what_was_left_out)
{
	m_syntax.beep = []() { OXTOrTellScript(false); };
	EXPECT_EQ(number_of(run("beep\nreturn \"went on\"")), kNoMemory);
	EXPECT_EQ(m_syntax.beeps, 1);
	EXPECT_FALSE(OXTErrorIsPending());
	EXPECT_FALSE(OXTMemoryHasFailed());

	// where a loop, and a script of its own, run statements too
	EXPECT_EQ(number_of(run("repeat 3\nbeep\nend repeat\nreturn \"went on\"")), kNoMemory);
	EXPECT_EQ(m_syntax.beeps, 2);
	EXPECT_EQ(number_of(run("if true then\nbeep\nend if\nreturn \"went on\"")), kNoMemory);
	EXPECT_EQ(m_syntax.beeps, 3);

	// and it can go on from there
	EXPECT_EQ(run("try\nbeep\nreturn \"went on\"\ncatch e\nreturn \"caught\" && (e begins with \"1,\")\nend try"), "caught true");
	EXPECT_EQ(m_syntax.beeps, 4);

	// Nothing was left out
	m_syntax.beep = []() { OXTOrTellScript(true); };
	EXPECT_EQ(run("beep\nreturn \"went on\""), "went on");
}

#ifndef __EMSCRIPTEN__
// A browser's page or a player can miss something in a thread of the system's
TEST_F(no_memory, another_thread_can_tell_the_script)
{
	m_syntax.beep = []() { std::thread(OXTNoMemoryTellScriptFromThread).join(); };
	EXPECT_EQ(number_of(run("beep\nreturn \"went on\"")), kNoMemory);
	EXPECT_EQ(m_syntax.beeps, 1);
	EXPECT_FALSE(OXTErrorIsPending());
	EXPECT_FALSE(OXTMemoryHasFailed());

	// once
	m_syntax.beep = []() {};
	EXPECT_EQ(run("beep\nreturn \"went on\""), "went on");
}
#endif

TEST_F(no_memory, what_nobody_looks_at_is_no_error)
{
	// A picture that is too large to draw, for one
	m_syntax.beep = []() { EXPECT_FALSE(OXTErrorThrowOutOfMemory()); };
	EXPECT_EQ(run("beep\nreturn \"went on\""), "went on");

	// and who looks for an error of their own later doesn't find this one
	EXPECT_FALSE(OXTErrorIsPending());
	EXPECT_FALSE(OXTMemoryHasFailed());
}

TEST_F(no_memory, what_was_left_out_before_is_not_the_script_s)
{
	// By what the engine did for the user, say, before the message that this is
	ASSERT_TRUE(m_object->compile("on test\nbeep\nbeep\nend test"));
	m_syntax.beep = []() {};
	OXTNoMemoryTellScript();
	OXTHandler *t_handler;
	ASSERT_EQ(m_object->gethandlers()->findhandler(HT_MESSAGE, OXTNAME("test"), t_handler), ES_NORMAL);
	OXTExecContext ctxt(m_object, m_object->gethandlers(), t_handler);
	EXPECT_EQ(t_handler->exec(ctxt, nullptr), ES_NORMAL);
	EXPECT_EQ(m_syntax.beeps, 2);
}

TEST_F(no_memory, an_error_stays_the_error_it_is)
{
	OXTExecContext ctxt(m_object, m_object->gethandlers(), nullptr);
	ctxt.LegacyThrow(EE_DO_ABORT);
	std::string t_error = text_of(*OXTeerror);
	OXTNoMemoryTellScript();
	EXPECT_EQ(OXTNoMemoryAfterStatement(ctxt, ES_ERROR), ES_ERROR);
	EXPECT_EQ(text_of(*OXTeerror), t_error);
	OXTeerror->clear();

	// A statement that fails for want of memory often says no more than that it failed
	EXPECT_FALSE(OXTErrorThrowOutOfMemory());
	EXPECT_EQ(OXTNoMemoryAfterStatement(ctxt, ES_ERROR), ES_ERROR);
	EXPECT_FALSE(OXTeerror->isempty());
	OXTeerror->clear();
	EXPECT_EQ(OXTNoMemoryAfterStatement(ctxt, ES_ERROR), ES_ERROR);
	EXPECT_TRUE(OXTeerror->isempty());

	OXTNoMemoryTellScript();
	EXPECT_EQ(OXTNoMemoryAfterStatement(ctxt, ES_EXIT_HANDLER), ES_ERROR);
	EXPECT_FALSE(OXTeerror->isempty());
	OXTeerror->clear();
	EXPECT_EQ(OXTNoMemoryAfterStatement(ctxt, ES_EXIT_HANDLER), ES_EXIT_HANDLER);
}

// What the steps after the one that failed have to say comes after that it was for want of memory
TEST_F(no_memory, why_it_failed_comes_first)
{
	OXTExecContext ctxt(m_object, m_object->gethandlers(), nullptr);
	EXPECT_FALSE(OXTErrorThrowOutOfMemory());
	ctxt.Throw();
	ctxt.LegacyThrow(EE_PROPERTY_NOPROP);
	ctxt.LegacyThrow(EE_PUT_BADEXP);
	std::string t_error = text_of(*OXTeerror);
	EXPECT_EQ(t_error.rfind(std::to_string(EE_NO_MEMORY) + ",", 0), 0u) << t_error;
	EXPECT_EQ(std::count(t_error.begin(), t_error.end(), '\n'), 2) << t_error;
	EXPECT_EQ(OXTNoMemoryAfterStatement(ctxt, ES_ERROR), ES_ERROR);
	EXPECT_EQ(text_of(*OXTeerror), t_error);
	OXTeerror->clear();

	// (And no more once it is over)
	ctxt.LegacyThrow(EE_PROPERTY_NOPROP);
	EXPECT_EQ(text_of(*OXTeerror).rfind(std::to_string(EE_PROPERTY_NOPROP) + ",", 0), 0u);
	OXTeerror->clear();
}

class text_writer : public ScriptLanguage
{
};

TEST_F(text_writer, puts_the_pieces_together)
{
	OXTTextWriter t_writer;
	t_writer.Append("<p>");
	t_writer.Append(OXTSTR("one"));
	t_writer.AppendChar(0x20ac);
	t_writer.AppendNativeChars(reinterpret_cast<const char_t *>("two and"), 3);
	t_writer.AppendSubstring(OXTSTR("one two three"), OXTRangeMake(3, 4));
	t_writer.AppendFormat("%d,%@", 7, OXTSTR("</p>"));
	EXPECT_TRUE(t_writer.IsWhole());
	EXPECT_EQ(t_writer.GetLength(), 20u);

	OXTAutoStringRef t_text, t_expected;
	ASSERT_TRUE(t_writer.Finish(&t_text));
	const char kExpected[] = "<p>one\xE2\x82\xACtwo two7,</p>";
	ASSERT_TRUE(OXTStringCreateWithBytes(reinterpret_cast<const byte_t *>(kExpected), sizeof(kExpected) - 1,
			kOXTStringEncodingUTF8, false, &t_expected));
	EXPECT_TRUE(OXTStringIsEqualTo(*t_text, *t_expected, kOXTStringOptionCompareExact));
	EXPECT_FALSE(OXTStringIsMutable(*t_text));
}

#ifdef OXT_CAN_RUN_OUT_OF_MEMORY
// A text that there is no memory for has no end: nothing is put after the piece that is missing,
// even if there is memory for that
static int write_more_than_fits(void)
{
	struct rlimit t_limit;
	t_limit.rlim_cur = t_limit.rlim_max = size_t(512) * 1024 * 1024;
	OXTAutoArray<char_t> t_piece;
	if (!t_piece.New(1024 * 1024) || setrlimit(RLIMIT_AS, &t_limit) != 0)
		return 1;
	memset(t_piece.Ptr(), 'x', t_piece.Size());

	OXTTextWriter t_writer;
	for (int i = 0; i < 1024 && t_writer.IsWhole(); i++)
		t_writer.AppendNativeChars(t_piece.Ptr(), t_piece.Size());
	if (t_writer.IsWhole())
		return 2;
	t_writer.Append("x");
	t_writer.AppendChar('x');
	t_writer.AppendFormat("%d", 7);
	if (t_writer.IsWhole() || t_writer.GetLength() != 0)
		return 3;
	OXTStringRef t_text = nullptr;
	return t_writer.Finish(t_text) || t_text != nullptr ? 4 : 0;
}

TEST_F(text_writer, no_text_comes_out_with_a_piece_missing)
{
	EXPECT_EXIT(_exit(write_more_than_fits()), ::testing::ExitedWithCode(0), "");
}

// In a process that gets only a little more memory: takes all there is, and the reserve. A script
// is told of that once, and again when it happens again. Returns 0 if all went as it should.
static int run_out_of_memory(OXTExecContext& ctxt)
{
	unsigned long t_pages = 0;
	FILE *t_file = fopen("/proc/self/statm", "r");
	if (t_file == nullptr)
		return 1;
	bool t_is_read = fscanf(t_file, "%lu", &t_pages) == 1;
	fclose(t_file);
	if (!t_is_read)
		return 1;

	struct rlimit t_limit;
	t_limit.rlim_cur = t_limit.rlim_max = t_pages * sysconf(_SC_PAGESIZE) + 32 * 1024 * 1024;
	if (setrlimit(RLIMIT_AS, &t_limit) != 0)
		return 1;

	for (int i = 0; i < 4; i++)
	{
		// (As long as there is a reserve nobody has to be told of anything)
		if (OXTMemoryHasFailed() || OXTNoMemoryAfterStatement(ctxt, ES_NORMAL) != ES_NORMAL)
			return 2;

		struct Block { Block *next; } *t_blocks = nullptr, *t_block;
		while (!OXTMemoryHasFailed())
		{
			if (!OXTMemoryAllocate(kOXTMemorySmallBlock, t_block))
				return 3;
			t_block->next = t_blocks;
			t_blocks = t_block;
		}

		// A statement that there was no memory for has told the script, which goes on after its
		// "catch". One that failed for another reason has not.
		if (i >= 2)
		{
			ctxt.LegacyThrow(i == 2 ? EE_NO_MEMORY : EE_DO_ABORT);
			if (OXTNoMemoryAfterStatement(ctxt, ES_ERROR) != ES_ERROR)
				return 9;
			OXTeerror->clear();
			ctxt.IgnoreLastError();
			if (OXTNoMemoryAfterStatement(ctxt, ES_NORMAL) != (i == 2 ? ES_NORMAL : ES_ERROR))
				return 10;
			OXTeerror->clear();
			ctxt.IgnoreLastError();
			while (t_blocks != nullptr)
			{
				t_block = t_blocks;
				t_blocks = t_block->next;
				OXTMemoryDeallocate(t_block);
			}
			if (OXTNoMemoryAfterStatement(ctxt, ES_NORMAL) != ES_NORMAL)
				return 11;
			continue;
		}

		// Not when the handler ends with it, as it may let go of what it has
		if (OXTNoMemoryAfterStatement(ctxt, ES_EXIT_HANDLER) != ES_EXIT_HANDLER)
			return 4;
		if (OXTNoMemoryAfterStatement(ctxt, ES_NORMAL) != ES_ERROR || OXTeerror->isempty())
			return 5;
		OXTeerror->clear();
		ctxt.IgnoreLastError();

		// Once is enough, unless something is left out
		if (OXTNoMemoryAfterStatement(ctxt, ES_NORMAL) != ES_NORMAL)
			return 6;
		OXTNoMemoryTellScript();
		if (OXTNoMemoryAfterStatement(ctxt, ES_NORMAL) != ES_ERROR)
			return 7;
		OXTeerror->clear();
		ctxt.IgnoreLastError();

		// The script lets go of what it has, and all is well
		while (t_blocks != nullptr)
		{
			t_block = t_blocks;
			t_blocks = t_block->next;
			OXTMemoryDeallocate(t_block);
		}
		if (OXTNoMemoryAfterStatement(ctxt, ES_NORMAL) != ES_NORMAL || OXTMemoryHasFailed())
			return 8;
	}
	return 0;
}

TEST_F(no_memory, the_script_is_told_that_there_is_none_left)
{
	OXTExecContext ctxt(m_object, m_object->gethandlers(), nullptr);
	EXPECT_EXIT(_exit(run_out_of_memory(ctxt)), ::testing::ExitedWithCode(0), "");
}
#endif
