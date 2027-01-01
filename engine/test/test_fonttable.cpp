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

#include "gtest/gtest.h"

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "font.h"
#include "osspec.h"
#include "oxtio.h"
#include "stackfileformat.h"

#include <string>

// The fonts of a stack file (fonttable.cpp): the objects and texts in it have the number of theirs,
// which is two bytes.

class font_table : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(OXTInitialize());
		ASSERT_TRUE(OXTLogicalFontTableInitialize());
	}

	void TearDown() override
	{
		OXTLogicalFontTableFinalize();
		OXTFinalize();
	}

	// A table with so many fonts of one name, whose sizes are from 1 on
	static bool Load(uint16_t p_count)
	{
		std::string t_table = Number(p_count);
		for (uint32_t i = 1; i <= p_count; i++)
			t_table += Number(uint16_t(i & 0x7fff)) + Number(uint16_t(i >> 15)) + Number(5) + "Font" + '\0';
		IO_handle t_stream = OXTS_fakeopen(t_table.data(), uindex_t(t_table.size()));
		bool t_is_loaded = t_stream != nullptr && OXTLogicalFontTableLoad(t_stream, kOXTStackFileFormatVersion_5_5) == IO_NORMAL;
		if (t_stream != nullptr)
			OXTS_close(t_stream);
		return t_is_loaded;
	}

	static IO_stat Save(size_t& r_size)
	{
		IO_handle t_stream = OXTS_fakeopenwrite();
		IO_stat t_stat = OXTLogicalFontTableSave(t_stream, kOXTStackFileFormatVersion_5_5);
		void *t_buffer = nullptr;
		r_size = 0;
		OXTS_closetakingbuffer(t_stream, t_buffer, r_size);
		free(t_buffer);
		return t_stat;
	}

private:
	static std::string Number(uint16_t p_number)
	{
		return { char(p_number >> 8), char(p_number) };
	}
};

// With a font more than there are numbers for, the number of fonts in the file was 0, and the rest of
// it was read as something else
TEST_F(font_table, has_no_more_fonts_than_there_are_numbers)
{
	ASSERT_TRUE(Load(UINT16_MAX));
	size_t t_size;
	EXPECT_EQ(IO_NORMAL, Save(t_size));
	EXPECT_EQ(2 + 11 * size_t(UINT16_MAX), t_size);

	// (One that is there already)
	OXTLogicalFontTableAdd(OXTNAME("Font"), 0, 12, false);
	EXPECT_EQ(IO_NORMAL, Save(t_size));
	EXPECT_EQ(11, OXTLogicalFontTableMap(OXTNAME("Font"), 0, 12, false));

	OXTLogicalFontTableAdd(OXTNAME("Another"), 0, 12, false);
	EXPECT_EQ(IO_ERROR, Save(t_size));
	EXPECT_EQ(0u, t_size);

	// The next one is as good as new
	OXTLogicalFontTableFinish();
	OXTLogicalFontTableAdd(OXTNAME("Another"), 0, 12, false);
	EXPECT_EQ(IO_NORMAL, Save(t_size));
	EXPECT_EQ(2 + 6 + 8, int(t_size));
}
