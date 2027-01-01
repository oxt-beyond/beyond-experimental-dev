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

// OXT-Beyond: text in one of the older code pages, as RTF has it, on Linux: the C library reads
// it, and it takes memory of its own for that (dsklnx.cpp). What comes out of RTF in them is
// tested by tests/lcs/core/field/rtf.livecodescript.

#include "gtest/gtest.h"

#include "prefix.h"

#include "engine_with_objects.h"

#include "nomemory.h"
#include "text.h"

// (The address sanitizer needs more address space than such a process gets)
#if defined(__linux__) && !defined(__ANDROID__) && !defined(__SANITIZE_ADDRESS__)

#include <sys/resource.h>
#include <unistd.h>

namespace
{

class code_pages : public EngineWithObjects
{
};

// The letter that a byte of a code page is, 0 if nothing comes out
unichar_t letter_of(uint32_t p_code_page, uint8_t p_byte)
{
	unichar_t t_letters[4] = {};
	uint4 t_used = 0;
	if (!OXTTextEncodeToUnicode(OXTTextEncoding(kOXTTextEncodingWindowsNative + p_code_page), &p_byte, 1,
			t_letters, sizeof(t_letters), t_used) || t_used != sizeof(unichar_t))
		return 0;
	return t_letters[0];
}

// Takes the memory there is, in a process that gets only a little more than it has. The engine's
// reserve stays as it is (docs/development/memory-and-failures.md)
class AllMemory
{
public:
	bool Limit()
	{
		unsigned long t_pages = 0;
		FILE *t_file = fopen("/proc/self/statm", "r");
		if (t_file == nullptr)
			return false;
		bool t_is_read = fscanf(t_file, "%lu", &t_pages) == 1;
		fclose(t_file);

		struct rlimit t_limit;
		t_limit.rlim_cur = t_limit.rlim_max = t_pages * sysconf(_SC_PAGESIZE) + 32 * 1024 * 1024;
		return t_is_read && setrlimit(RLIMIT_AS, &t_limit) == 0;
	}

	void Take()
	{
		for (size_t t_size = 1024 * 1024; t_size >= 4096; t_size /= 4)
			while (Block *t_block = static_cast<Block *>(malloc(t_size)))
			{
				t_block->next = m_blocks;
				m_blocks = t_block;
			}
	}

	void GiveBack()
	{
		while (Block *t_block = m_blocks)
		{
			m_blocks = t_block->next;
			free(t_block);
		}
	}

private:
	struct Block
	{
		Block *next;
	};
	Block *m_blocks = nullptr;
};

// Returns 0 if all went as it should
int read_letters_without_memory()
{
	AllMemory t_memory;
	if (!t_memory.Limit())
		return 1;
	t_memory.Take();
	uint32_t t_left_out = OXTNoMemoryGetCount();

	// As long as there is a reserve, it is enough for this
	if (letter_of(1251, 0xE0) != 0x0430)
		return 2;
	if (!OXTMemoryHasFailed() || OXTNoMemoryGetCount() != t_left_out)
		return 3;

	// Without it the letter is missing, and the script is told
	t_memory.Take();
	if (letter_of(1253, 0xE1) != 0)
		return 4;
	if (OXTNoMemoryGetCount() == t_left_out)
		return 5;

	// That is so as long as there is no memory. (Nothing came out from then on.)
	t_memory.GiveBack();
	if (!OXTMemoryRecover())
		return 6;
	return letter_of(1253, 0xE1) == 0x03B1 ? 0 : 7;
}

} // namespace

TEST_F(code_pages, one_that_there_was_no_memory_for_can_be_read_later)
{
	EXPECT_EXIT(_exit(read_letters_without_memory()), ::testing::ExitedWithCode(0), "");
}

TEST_F(code_pages, a_page_that_nobody_knows_is_read_as_that_of_windows)
{
	uint32_t t_left_out = OXTNoMemoryGetCount();
	EXPECT_EQ(letter_of(1252, 0x80), 0x20AC);
	EXPECT_EQ(letter_of(4711, 0x80), 0x20AC);
	EXPECT_EQ(letter_of(4711, 'a'), 'a');
	EXPECT_EQ(OXTNoMemoryGetCount(), t_left_out);
}

#endif
