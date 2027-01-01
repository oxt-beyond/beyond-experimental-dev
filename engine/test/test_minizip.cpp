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

// OXT-Beyond: the zip archive that an installer carries, and that a web page has
// its application in (minizip.h). Only the installer's engine and the web's have
// the code that reads one.

#include "gtest/gtest.h"

#include "prefix.h"

#include "minizip.h"

#include <string>
#include <vector>

#if defined(MODE_INSTALLER)

namespace
{

// One item, as the archive tells of it. A test can say what is not so
struct Item
{
	std::string name;
	uint16_t compression;
	std::string data;
	uint32_t checksum;
	uint32_t size;
};

const uint16_t kStored = 0, kDeflated = 8;

// What "hello" is in the two ways, and its checksum. The second is a block of
// zlib's that is marked as the last one, and as not compressed
const std::string kHello = "hello";
const std::string kHelloDeflated("\x01\x05\x00\xfa\xffhello", 10);
const uint32_t kHelloChecksum = 0x3610a686;

std::string number(uint32_t p_value, int p_bytes)
{
	std::string t_bytes;
	for (int i = 0; i < p_bytes; i++)
		t_bytes += (char)(p_value >> (8 * i));
	return t_bytes;
}

std::string archive(const std::vector<Item>& p_items)
{
	std::string t_data, t_directory;
	for (const Item& t_item : p_items)
	{
		// What the two headers of an item have in common: the version of zip,
		// the flags, how it is compressed, the time, the date, and then these
		std::string t_common = number(20, 2) + number(0, 2) + number(t_item.compression, 2) + number(0, 4)
			+ number(t_item.checksum, 4) + number((uint32_t)t_item.data.size(), 4) + number(t_item.size, 4)
			+ number((uint32_t)t_item.name.size(), 2) + number(0, 2);
		t_directory += "PK\x01\x02" + number(20, 2) + t_common + number(0, 2 + 2 + 2 + 4)
			+ number((uint32_t)t_data.size(), 4) + t_item.name;
		t_data += "PK\x03\x04" + t_common + t_item.name + t_item.data;
	}
	return t_data + t_directory + "PK\x05\x06" + number(0, 4) + number((uint32_t)p_items.size(), 2)
		+ number((uint32_t)p_items.size(), 2) + number((uint32_t)t_directory.size(), 4)
		+ number((uint32_t)t_data.size(), 4) + number(0, 2);
}

class Archive
{
public:
	Archive(const std::string& p_bytes)
		: m_bytes(p_bytes), m_zip(nil)
	{
		m_open = OXTMiniZipOpen(m_bytes.data(), (uint32_t)m_bytes.size(), m_zip);
	}

	~Archive()
	{
		OXTMiniZipClose(m_zip);
	}

	bool IsOpen() const
	{
		return m_open;
	}

	int Count()
	{
		int t_count = 0;
		OXTMiniZipListItems(m_zip, count_one, &t_count);
		return t_count;
	}

	bool Has(const char *p_name)
	{
		OXTMiniZipItemInfo t_info;
		return OXTMiniZipDescribeItem(m_zip, *OXTStringRefFor(p_name), t_info);
	}

	// Whether the item came out of it, and what did
	bool Get(const char *p_name, std::string& r_data)
	{
		r_data.clear();
		return OXTMiniZipExtractItem(m_zip, *OXTStringRefFor(p_name), add, &r_data);
	}

	// The same, in one piece
	bool GetWhole(const char *p_name, std::string& r_data)
	{
		void *t_bytes = nil;
		uint32_t t_count = 0;
		if (!OXTMiniZipExtractItemToMemory(m_zip, *OXTStringRefFor(p_name), t_bytes, t_count))
			return false;
		r_data.assign((const char *)t_bytes, t_count);
		OXTMemoryDeallocate(t_bytes);
		return true;
	}

private:
	struct OXTStringRefFor
	{
		OXTStringRefFor(const char *p_name)
		{
			/* UNCHECKED */ OXTStringCreateWithCString(p_name, &m_name);
		}

		OXTStringRef operator * () const
		{
			return *m_name;
		}

		OXTAutoStringRef m_name;
	};

	static bool count_one(void *p_count, OXTStringRef)
	{
		*(int *)p_count += 1;
		return true;
	}

	static bool add(void *p_data, const void *p_bytes, uint32_t p_count, uint32_t p_offset, uint32_t)
	{
		EXPECT_EQ(p_offset, ((std::string *)p_data)->size());
		((std::string *)p_data)->append((const char *)p_bytes, p_count);
		return true;
	}

	std::string m_bytes;
	OXTMiniZipRef m_zip;
	bool m_open;
};

class minizip: public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(OXTInitialize());
	}

	void TearDown() override
	{
		OXTFinalize();
	}
};

// An archive with one item, "it", with this data
std::string one(uint16_t p_compression, const std::string& p_data, uint32_t p_checksum = kHelloChecksum)
{
	return archive({ { "it", p_compression, p_data, p_checksum, (uint32_t)kHello.size() } });
}

} // namespace

TEST_F(minizip, items_come_out_as_they_went_in)
{
	Archive t_archive(archive({ { "stored", kStored, kHello, kHelloChecksum, 5 },
	                            { "d", kDeflated, kHelloDeflated, kHelloChecksum, 5 },
	                            { "folder/empty", kStored, "", 0, 0 } }));
	ASSERT_TRUE(t_archive.IsOpen());
	EXPECT_EQ(t_archive.Count(), 3);

	std::string t_data;
	for (const char *t_name : { "stored", "d", "STORED" })
	{
		EXPECT_TRUE(t_archive.Has(t_name)) << t_name;
		EXPECT_TRUE(t_archive.Get(t_name, t_data)) << t_name;
		EXPECT_EQ(t_data, kHello) << t_name;
		EXPECT_TRUE(t_archive.GetWhole(t_name, t_data)) << t_name;
		EXPECT_EQ(t_data, kHello) << t_name;
	}
	EXPECT_TRUE(t_archive.Get("folder/empty", t_data));
	EXPECT_EQ(t_data, "");
}

TEST_F(minizip, small_archives_are_archives)
{
	Archive t_empty(archive({}));
	EXPECT_TRUE(t_empty.IsOpen());
	EXPECT_EQ(t_empty.Count(), 0);

	Archive t_short_name(archive({ { "a", kStored, kHello, kHelloChecksum, 5 } }));
	EXPECT_TRUE(t_short_name.IsOpen());
	EXPECT_EQ(t_short_name.Count(), 1);
}

TEST_F(minizip, an_item_that_is_not_there_is_an_error)
{
	Archive t_archive(one(kStored, kHello));
	ASSERT_TRUE(t_archive.IsOpen());
	std::string t_data;
	EXPECT_FALSE(t_archive.Has("other"));
	EXPECT_FALSE(t_archive.Get("other", t_data));
	EXPECT_FALSE(t_archive.GetWhole("other", t_data));
}

TEST_F(minizip, a_damaged_item_is_an_error)
{
	std::string t_data;
	// One letter is another one. What there is comes out all the same
	EXPECT_FALSE(Archive(one(kStored, "hellO")).Get("it", t_data));
	EXPECT_EQ(t_data, "hellO");
	EXPECT_FALSE(Archive(one(kDeflated, std::string("\x01\x05\x00\xfa\xffhellO", 10))).Get("it", t_data));
	EXPECT_EQ(t_data, "hellO");
	// More data than the archive says, and a size that the archive has no room for
	EXPECT_FALSE(Archive(archive({ { "it", kDeflated, kHelloDeflated, kHelloChecksum, 3 } })).GetWhole("it", t_data));
	EXPECT_FALSE(Archive(archive({ { "it", kStored, kHello, kHelloChecksum, 100000 } })).Get("it", t_data));
	EXPECT_FALSE(Archive(archive({ { "it", kStored, kHello, kHelloChecksum, 0xffffffff } })).Get("it", t_data));
	// A block of a kind that there is none of: this never came to an end
	EXPECT_FALSE(Archive(one(kDeflated, "\x07 and more")).Get("it", t_data));
	// Data that ends too early
	EXPECT_FALSE(Archive(one(kDeflated, kHelloDeflated.substr(0, 7))).Get("it", t_data));
	EXPECT_FALSE(Archive(one(kDeflated, kHelloDeflated.substr(0, 7))).GetWhole("it", t_data));
}

TEST_F(minizip, what_is_no_archive_does_not_open)
{
	EXPECT_FALSE(Archive("").IsOpen());
	EXPECT_FALSE(Archive("PK").IsOpen());
	EXPECT_FALSE(Archive(std::string(1000, 'x')).IsOpen());
	// One that was cut short, and one whose list of items is damaged
	std::string t_bytes = one(kStored, kHello);
	EXPECT_FALSE(Archive(t_bytes.substr(0, t_bytes.size() - 4)).IsOpen());
	t_bytes[t_bytes.find("PK\x01\x02")] = 'x';
	EXPECT_FALSE(Archive(t_bytes).IsOpen());
	// One whose last name is longer than what is left of the list. It was read
	// up to 24 bytes past the end of the archive
	t_bytes = one(kStored, kHello);
	size_t t_name_length = t_bytes.find("PK\x01\x02") + 28;
	ASSERT_EQ(2, t_bytes[t_name_length]);
	for (int t_length : { 3, 20, 46, 47, 48, 49, 200 })
	{
		t_bytes[t_name_length] = (char)t_length;
		EXPECT_FALSE(Archive(t_bytes).IsOpen()) << t_length;
	}
}

#endif
