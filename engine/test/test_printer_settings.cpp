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

// OXT-Beyond: what the printerSettings are made of (MCDictionary), and the name
// of the printer in them. Stacks keep them in files and in properties, so data of
// every older version has to be read, and data that is cut off must do no harm.

#include "gtest/gtest.h"

#include "prefix.h"

#include "globdefs.h"

#include "printer.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

namespace
{

std::string pickled(MCDictionary& p_settings)
{
	void *t_buffer;
	uint4 t_length;
	p_settings . Pickle(t_buffer, t_length);
	std::string t_data((const char *)t_buffer, t_length);
	free(t_buffer);
	return t_data;
}

bool unpickle(MCDictionary& r_settings, const std::string& p_data)
{
	return r_settings . Unpickle(p_data . data(), (uint4)p_data . size());
}

std::string entry(MCDictionary& p_settings, uint4 p_key)
{
	MCString t_value;
	if (!p_settings . Get(p_key, t_value))
		return "(none)";
	return std::string(t_value . getstring(), t_value . getlength());
}

// The name that is read from settings, as UTF-8
std::string name_in(MCDictionary& p_settings)
{
	MCAutoStringRef t_name;
	if (!MCPrinterSettingsCopyName(p_settings, &t_name))
		return "(none)";
	MCAutoStringRefAsUTF8String t_text;
	EXPECT_TRUE(t_text . Lock(*t_name));
	return std::string(*t_text, t_text . Size());
}

void set_name(MCDictionary& x_settings, const char *p_name)
{
	MCAutoStringRef t_name;
	ASSERT_TRUE(MCStringCreateWithBytes((const byte_t *)p_name, strlen(p_name), kMCStringEncodingUTF8, false, &t_name));
	ASSERT_TRUE(MCPrinterSettingsSetName(x_settings, *t_name));
}

void append(std::string& x_data, uint32_t p_value)
{
	for(int i = 3; i >= 0; i--)
		x_data += (char)(p_value >> (8 * i));
}

// The head of the data, with the sum that it has to have
std::string with_head(const std::string& p_entries)
{
	uint32_t t_a, t_b;
	t_a = 1;
	t_b = 0;
	for(size_t i = 0; i < p_entries . size(); i++)
	{
		t_a = (t_a + (uint8_t)p_entries[i]) % 65521;
		t_b = (t_b + t_a) % 65521;
	}

	std::string t_data;
	append(t_data, 'QDCT');
	append(t_data, (uint32_t)(p_entries . size() + 12));
	append(t_data, (t_b << 16) | t_a);
	return t_data + p_entries;
}

std::string an_entry(uint32_t p_key, uint32_t p_length, const std::string& p_value)
{
	std::string t_data;
	append(t_data, p_key);
	append(t_data, p_length);
	return t_data + p_value;
}

// The kernel tests run without an environment, so the strings these checks make
// need libfoundation started and stopped around each test
class printer_settings: public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(MCInitialize());
	}

	void TearDown() override
	{
		MCFinalize();
	}
};

} // namespace

TEST_F(printer_settings, a_name_comes_back_with_every_letter)
{
	const char *t_names[] = {
		"OXT check one",
		"Imprimante d\xC3\xA9 bureau",
		"Drukarka z\xC5\x82o",
		"\xE3\x83\x97\xE3\x83\xAA\xE3\x83\xB3\xE3\x82\xBF 1",
		"with an accent of its own: e\xCC\x81",
		"\xF0\x9F\x96\xA8 printer",
		"" };

	for(const char *t_name : t_names)
	{
		MCDictionary t_settings;
		set_name(t_settings, t_name);
		EXPECT_EQ(name_in(t_settings), t_name);

		MCDictionary t_again;
		ASSERT_TRUE(unpickle(t_again, pickled(t_settings)));
		EXPECT_EQ(name_in(t_again), t_name);
	}
}

// An older engine reads 'NMEA', and looks for a printer with just that name: with
// a null at its end it found none (macOS), and with one entry more it still does
TEST_F(printer_settings, an_older_engine_reads_the_name)
{
	MCDictionary t_native;
	set_name(t_native, "OXT check one");
	EXPECT_EQ(entry(t_native, 'NMEA'), "OXT check one");
	EXPECT_EQ(entry(t_native, 'NMEU'), "(none)");

	MCDictionary t_other;
	set_name(t_other, "Drukarka z\xC5\x82o");
	EXPECT_EQ(entry(t_other, 'NMEA'), "Drukarka z?o");
	EXPECT_EQ(entry(t_other, 'NMEU'), "Drukarka z\xC5\x82o");
}

// LiveCode 6 on Windows, and every version on macOS until now
TEST_F(printer_settings, a_name_that_was_saved_with_a_null)
{
	MCDictionary t_settings;
	t_settings . Set('NMEA', MCString("OXT check one", 14));
	EXPECT_EQ(name_in(t_settings), "OXT check one");

	MCDictionary t_empty;
	t_empty . Set('NMEA', MCString("", 1));
	EXPECT_EQ(name_in(t_empty), "");

	MCDictionary t_none;
	t_none . Set('OSXS', MCString("no name here"));
	EXPECT_EQ(name_in(t_none), "(none)");
}

TEST_F(printer_settings, the_same_settings_are_the_same_data)
{
	std::string t_first;
	for(int i = 0; i < 20; i++)
	{
		// (memory that was used, for what is not written to show)
		std::vector<char> t_used(64 + i, (char)(0x55 + i));

		MCDictionary t_settings;
		set_name(t_settings, "One");
		t_settings . Set('OSXS', MCString("12345", 5));
		if (i == 0)
			t_first = pickled(t_settings);
		EXPECT_EQ(pickled(t_settings), t_first);
	}
	EXPECT_EQ(t_first, with_head(an_entry('OSXS', 5, std::string("12345\0\0\0", 8)) + an_entry('NMEA', 3, std::string("One\0", 4))));
}

TEST_F(printer_settings, data_that_is_cut_off_is_refused)
{
	MCDictionary t_whole;
	std::string t_entries = an_entry('NMEA', 5, std::string("Three\0\0\0", 8)) + an_entry('OSXS', 2, std::string("ab\0\0", 4));
	ASSERT_TRUE(unpickle(t_whole, with_head(t_entries)));
	EXPECT_EQ(entry(t_whole, 'NMEA'), "Three");
	EXPECT_EQ(entry(t_whole, 'OSXS'), "ab");

	// Cut off anywhere but between two entries, with a head that is right
	for(size_t t_size = 1; t_size < t_entries . size(); t_size++)
	{
		if (t_size == 16)
			continue;
		MCDictionary t_settings;
		EXPECT_FALSE(unpickle(t_settings, with_head(t_entries . substr(0, t_size)))) << t_size;
	}

	// An entry that says that it is longer than what is there
	const uint32_t t_lengths[] = { 5, 8, 0x7FFFFFFF, 0x80000000, 0xFFFFFFF8, 0xFFFFFFFC, 0xFFFFFFFD, 0xFFFFFFFF };
	for(uint32_t t_length : t_lengths)
	{
		MCDictionary t_settings;
		EXPECT_FALSE(unpickle(t_settings, with_head(an_entry('NMEA', t_length, "1234")))) << t_length;
	}

	// A head that is wrong, or none
	std::string t_wrong = with_head(t_entries);
	t_wrong[t_wrong . size() - 3] ^= 1;
	MCDictionary t_settings;
	EXPECT_FALSE(unpickle(t_settings, t_wrong));
	EXPECT_FALSE(unpickle(t_settings, with_head(t_entries) . substr(0, 11)));
	EXPECT_FALSE(unpickle(t_settings, ""));

	// Nothing in it is fine
	MCDictionary t_empty;
	EXPECT_TRUE(unpickle(t_empty, with_head("")));
	EXPECT_EQ(name_in(t_empty), "(none)");
}
