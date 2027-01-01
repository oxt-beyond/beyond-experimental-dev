/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
PARTICULAR PURPOSE.  See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

#include "gtest/gtest.h"

#include "prefix.h"

#if defined(_LINUX_DESKTOP) || defined(_LINUX_SERVER)

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "nomemory.h"
#include "osspec.h"
#include "system.h"
#include "text.h"

#include <string>

#include <sys/resource.h>
#include <unistd.h>

////////////////////////////////////////////////////////////////////////////////

// Text in one of Windows' code pages, as RTF has it: dsklnx.cpp has iconv read it

namespace
{

std::u16string Read(uint32_t p_page, const std::string& p_bytes)
{
	unichar_t t_letters[16];
	uint4 t_size = sizeof(t_letters);
	uint4 t_used = 0;
	if (!OXTsystem->TextConvertToUnicode(kOXTTextEncodingWindowsNative + p_page, p_bytes.data(), p_bytes.size(), t_letters, t_size, t_used))
		return u"no room";
	return std::u16string(t_letters, t_letters + t_used / 2);
}

class LinuxEncodings : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(OXTInitialize());
		if (OXTsystem == nil)
			OXTS_preinit();
	}

	void TearDown() override
	{
		OXTFinalize();
	}
};

} // namespace

TEST_F(LinuxEncodings, each_page_has_its_own_letters)
{
	EXPECT_EQ(u"a\u20AC", Read(1252, "a\x80"));
	EXPECT_EQ(u"a\u0105", Read(1250, "a\xB9"));
	EXPECT_EQ(u"a\u0430", Read(1251, "a\xE0"));

	// (one that there is not is read as 1252)
	EXPECT_EQ(u"a\u20AC", Read(4242, "a\x80"));
}

#if !defined(__SANITIZE_ADDRESS__)

// In a process that gets no more memory for a while: the script is told that the letters are
// missing, and with memory they are all there again. Returns 0 if it went like that.
static int read_without_memory(void)
{
	struct rlimit t_limit;
	if (getrlimit(RLIMIT_AS, &t_limit) != 0)
		return 1;
	rlim_t t_old_limit = t_limit.rlim_cur;

	// (The process has more than this already, so nothing that it gives back is of any use)
	t_limit.rlim_cur = 1024 * 1024;
	uint32_t t_count = OXTNoMemoryGetCount();
	if (setrlimit(RLIMIT_AS, &t_limit) != 0)
		return 1;
	std::u16string t_without = Read(1257, "a\xE0");
	t_limit.rlim_cur = t_old_limit;
	if (setrlimit(RLIMIT_AS, &t_limit) != 0)
		return 1;
	if (t_without == u"a\u0105")
		return 2;
	if (OXTNoMemoryGetCount() == t_count)
		return 3;

	t_count = OXTNoMemoryGetCount();
	if (Read(1257, "a\xE0") != u"a\u0105")
		return 4;
	return OXTNoMemoryGetCount() == t_count ? 0 : 5;
}

TEST_F(LinuxEncodings, a_page_that_had_no_memory_is_read_the_next_time)
{
	EXPECT_EXIT(_exit(read_without_memory()), ::testing::ExitedWithCode(0), "");
}

#endif

#endif
