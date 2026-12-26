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

// OXT-Beyond: the lines that the engine itself writes to the terminal
// (diagnostics.h). When it writes them, and what they say, is in
// tests/lcs/core/engine/diagnostics.livecodescript.

#include "gtest/gtest.h"

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "globals.h"
#include "diagnostics.h"

namespace
{

class diagnostics : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(MCInitialize());
		m_command = MCcmd;
		MCcmd = MCSTR("/usr/bin/engine");
	}

	void TearDown() override
	{
		MCcmd = m_command;
		MCFinalize();
	}

private:
	MCStringRef m_command;
};

} // namespace

TEST_F(diagnostics, a_line_is_what_it_is_given)
{
	testing::internal::CaptureStderr();
	MCDiagnosticsWriteLine("Startup error - %@", MCSTR("no reason, 100%"));
	MCDiagnosticsWriteLine("%d of %s", 2, "3");
	EXPECT_EQ(testing::internal::GetCapturedStderr(),
	          "Startup error - no reason, 100%\n2 of 3\n");
}

TEST_F(diagnostics, a_line_of_the_engine_has_its_path_in_front)
{
	testing::internal::CaptureStderr();
	MCDiagnosticsWriteEngineLine("Script has no handlers");
	MCDiagnosticsWriteEngineLine("line %d in %@: %@", 3, MCNAME("stack"), MCSTR("50%s"));
	EXPECT_EQ(testing::internal::GetCapturedStderr(),
	          "/usr/bin/engine: Script has no handlers\n"
	          "/usr/bin/engine: line 3 in stack: 50%s\n");
}

#ifndef _WIN32
// In UTF-8 or, for want of a letter, in none of the old encodings. (Windows has a
// code page for its terminal, which can be any)
TEST_F(diagnostics, a_letter_is_never_lost)
{
	const char k_name[] = "Gr\xc3\xb6n \xe6\x97\xa5";
	MCAutoStringRef t_name;
	ASSERT_TRUE(MCStringCreateWithBytes(reinterpret_cast<const byte_t *>(k_name), sizeof(k_name) - 1,
	                                    kMCStringEncodingUTF8, false, &t_name));
	MCcmd = *t_name;
	testing::internal::CaptureStderr();
	MCDiagnosticsWriteEngineLine("%@", *t_name);
	EXPECT_EQ(testing::internal::GetCapturedStderr(),
	          std::string(k_name) + ": " + k_name + "\n");
}
#endif
