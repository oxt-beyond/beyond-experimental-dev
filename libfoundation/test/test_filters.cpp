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



// Filters: base64, quoted-printable, gzip and URLs. Each is held against a
// plain way to do the same, and against what stands in its RFC.

#include "gtest/gtest.h"

#include "foundation.h"
#include "foundation-auto.h"
#include "foundation-filters.h"

#include "random_numbers.h"

#include <string>
#include <utility>

typedef std::string Bytes;

static void MakeData(const Bytes& p_bytes, MCDataRef& r_data)
{
	ASSERT_TRUE(MCDataCreateWithBytes(reinterpret_cast<const byte_t *>(p_bytes.data()), uindex_t(p_bytes.size()), r_data));
}

static void MakeText(const Bytes& p_chars, MCStringRef& r_text)
{
	ASSERT_TRUE(MCStringCreateWithNativeChars(reinterpret_cast<const char_t *>(p_chars.data()), uindex_t(p_chars.size()), r_text));
}

static Bytes BytesOf(MCDataRef p_data)
{
	return Bytes(reinterpret_cast<const char *>(MCDataGetBytePtr(p_data)), MCDataGetLength(p_data));
}

static Bytes CharsOf(MCStringRef p_text)
{
	MCAutoStringRefAsNativeChars t_native;
	const char_t *t_chars;
	uindex_t t_count;
	EXPECT_TRUE(t_native.Lock(p_text, t_chars, t_count));
	return Bytes(reinterpret_cast<const char *>(t_chars), t_count);
}

typedef bool (*FromDataToText)(MCDataRef, MCStringRef&);
typedef bool (*FromTextToData)(MCStringRef, MCDataRef&);

static Bytes Encoded(FromDataToText p_encode, const Bytes& p_bytes)
{
	MCAutoDataRef t_data;
	MCAutoStringRef t_text;
	MakeData(p_bytes, &t_data);
	EXPECT_TRUE(p_encode(*t_data, &t_text));
	return CharsOf(*t_text);
}

static Bytes Decoded(FromTextToData p_decode, const Bytes& p_chars)
{
	MCAutoStringRef t_text;
	MCAutoDataRef t_data;
	MakeText(p_chars, &t_text);
	EXPECT_TRUE(p_decode(*t_text, &t_data));
	return BytesOf(*t_data);
}

static Bytes MadeUpBytes(Numbers& p_numbers, uindex_t p_count, uindex_t p_kinds)
{
	Bytes t_bytes;
	for (uindex_t i = 0; i < p_count; i++)
		t_bytes.push_back(char(p_numbers.below(p_kinds)));
	return t_bytes;
}

////////////////////////////////////////////////////////////////////////////////

static const char k64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static Bytes Plain64(const Bytes& p_bytes)
{
	Bytes t_chars;
	for (size_t i = 0; i < p_bytes.size(); i += 3)
	{
		const auto At = [&](size_t p_at) { return p_at < p_bytes.size() ? uint32_t(uint8_t(p_bytes[p_at])) : 0; };
		uint32_t t_bits = At(i) << 16 | At(i + 1) << 8 | At(i + 2);
		t_chars += k64[t_bits >> 18];
		t_chars += k64[(t_bits >> 12) & 63];
		t_chars += i + 1 < p_bytes.size() ? k64[(t_bits >> 6) & 63] : '=';
		t_chars += i + 2 < p_bytes.size() ? k64[t_bits & 63] : '=';
		// (a line has 72 characters, and one that is full always ends)
		if (i % 54 == 51)
			t_chars += '\n';
	}
	return t_chars;
}

TEST(filters, base64)
{
	// RFC 4648, section 10
	static const std::pair<const char *, const char *> kExamples[] =
	{
		{ "", "" }, { "f", "Zg==" }, { "fo", "Zm8=" }, { "foo", "Zm9v" },
		{ "foob", "Zm9vYg==" }, { "fooba", "Zm9vYmE=" }, { "foobar", "Zm9vYmFy" },
	};
	for (const auto& t_case : kExamples)
	{
		EXPECT_EQ(Encoded(MCFiltersBase64Encode, t_case.first), t_case.second);
		EXPECT_EQ(Decoded(MCFiltersBase64Decode, t_case.second), t_case.first);
	}

	Numbers t_numbers(64);
	for (uindex_t t_length = 0; t_length < 400; t_length++)
	{
		Bytes t_bytes = MadeUpBytes(t_numbers, t_length, 256);
		Bytes t_chars = Encoded(MCFiltersBase64Encode, t_bytes);
		ASSERT_EQ(t_chars, Plain64(t_bytes)) << t_length;
		ASSERT_EQ(Decoded(MCFiltersBase64Decode, t_chars), t_bytes) << t_length;

		// what is no base64 is passed over, wherever it is
		for (int i = 0; i < 5; i++)
			t_chars.insert(t_numbers.below(uindex_t(t_chars.size()) + 1), 1, " \r\n\t-_.\xe9"[t_numbers.below(8)]);
		ASSERT_EQ(Decoded(MCFiltersBase64Decode, t_chars), t_bytes) << t_length;

		// and it can end without the signs that fill it up
		while (!t_chars.empty() && strchr(k64, t_chars.back()) == nullptr)
			t_chars.pop_back();
		ASSERT_EQ(Decoded(MCFiltersBase64Decode, t_chars), t_bytes) << t_length;
	}
}

// What is not right has always given this
TEST(filters, base64_that_is_not_right)
{
	EXPECT_EQ(Decoded(MCFiltersBase64Decode, "Z"), "");
	EXPECT_EQ(Decoded(MCFiltersBase64Decode, "="), "");
	EXPECT_EQ(Decoded(MCFiltersBase64Decode, "===="), "");
	EXPECT_EQ(Decoded(MCFiltersBase64Decode, "Zm9vY"), "foo");
	EXPECT_EQ(Decoded(MCFiltersBase64Decode, "Zg==Zg=="), "f");
	EXPECT_EQ(Decoded(MCFiltersBase64Decode, "Zm=v"), "f");
	EXPECT_EQ(Decoded(MCFiltersBase64Decode, Bytes("Zm9v\0Zm9v", 9)), "foo");
	EXPECT_EQ(Decoded(MCFiltersBase64Decode, "....."), "");
}

////////////////////////////////////////////////////////////////////////////////

TEST(filters, quoted_printable)
{
	EXPECT_EQ(Encoded(MCFiltersQuotedPrintableEncode, "a=b\xe9 \r\nc\t"), "a=3Db=E9=20\r\nc=09");
	EXPECT_EQ(Decoded(MCFiltersQuotedPrintableDecode, "a=3Db=e9=20\r\nc=09"), "a=b\xe9 \r\nc\t");
	// soft line breaks go, and what is no code stays
	EXPECT_EQ(Decoded(MCFiltersQuotedPrintableDecode, "ab=\r\ncd=\nef=xy=4=="), "abcdef=xy=4==");
	EXPECT_EQ(Decoded(MCFiltersQuotedPrintableDecode, "=4"), "=4");
	EXPECT_EQ(Decoded(MCFiltersQuotedPrintableDecode, "="), "=");

	Numbers t_numbers(76);
	for (uindex_t t_case = 0; t_case < 600; t_case++)
	{
		Bytes t_bytes = MadeUpBytes(t_numbers, t_numbers.below(500), 256);
		// (most of them are letters in half of the cases)
		if (t_case % 2 == 0)
			for (char& t_byte : t_bytes)
				if (t_numbers.below(20) != 0)
					t_byte = 'a' + t_numbers.below(26);
		Bytes t_chars = Encoded(MCFiltersQuotedPrintableEncode, t_bytes);
		ASSERT_EQ(Decoded(MCFiltersQuotedPrintableDecode, t_chars), t_bytes) << t_case;
		size_t t_start = 0;
		while (t_start < t_chars.size())
		{
			size_t t_end = t_chars.find_first_of("\r\n", t_start);
			if (t_end == Bytes::npos)
				t_end = t_chars.size();
			ASSERT_LE(t_end - t_start, 76u) << t_case;
			t_start = t_end + 1;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////

static Bytes Compressed(const Bytes& p_bytes)
{
	MCAutoDataRef t_data, t_compressed;
	MakeData(p_bytes, &t_data);
	EXPECT_TRUE(MCFiltersCompress(*t_data, &t_compressed));
	EXPECT_TRUE(MCFiltersIsCompressed(*t_compressed));
	return BytesOf(*t_compressed);
}

// What is in it, or "refused"
static Bytes Decompressed(const Bytes& p_bytes)
{
	MCAutoDataRef t_data, t_decompressed;
	MakeData(p_bytes, &t_data);
	if (!MCFiltersDecompress(*t_data, &t_decompressed))
	{
		MCErrorReset();
		return "refused";
	}
	return BytesOf(*t_decompressed);
}

static bool IsCompressed(const Bytes& p_bytes)
{
	MCAutoDataRef t_data;
	MakeData(p_bytes, &t_data);
	return MCFiltersIsCompressed(*t_data);
}

static Bytes LittleEndian(uint32_t p_number)
{
	Bytes t_bytes;
	for (int i = 0; i < 4; i++)
		t_bytes.push_back(char(p_number >> (8 * i)));
	return t_bytes;
}

static const Bytes kGzipHeader("\x1f\x8b\x08\0\0\0\0\0\0\x03", 10);

TEST(filters, gzip)
{
	// a block that is stored as it is, whose bytes are known
	const Bytes t_stored = kGzipHeader + Bytes("\x01\x05\x00\xfa\xffhello", 10) + LittleEndian(0x3610a686) + LittleEndian(5);
	EXPECT_EQ(Decompressed(t_stored), "hello");

	Bytes t_compressed = Compressed("hello");
	EXPECT_EQ(t_compressed.substr(0, 10), kGzipHeader);
	EXPECT_EQ(t_compressed.substr(t_compressed.size() - 8), t_stored.substr(t_stored.size() - 8));

	Numbers t_numbers(1952);
	for (uindex_t t_case = 0; t_case < 400; t_case++)
	{
		// (with few kinds of bytes there is more to compress)
		static const uindex_t kKinds[] = { 1, 2, 10, 256 };
		Bytes t_bytes = MadeUpBytes(t_numbers, t_numbers.below(t_case < 380 ? 300 : 200000), kKinds[t_case % 4]);
		ASSERT_EQ(Decompressed(Compressed(t_bytes)), t_bytes) << t_case;
	}
	// a thousandth of its size
	Bytes t_zeros(3000000, 0);
	Bytes t_small = Compressed(t_zeros);
	EXPECT_LT(t_small.size(), 3000u);
	EXPECT_TRUE(Decompressed(t_small) == t_zeros);
}

TEST(filters, what_is_gzip)
{
	Bytes t_header = kGzipHeader;
	EXPECT_TRUE(IsCompressed(t_header));
	EXPECT_FALSE(IsCompressed(t_header.substr(0, 9)));
	EXPECT_FALSE(IsCompressed(""));
	for (int i = 0; i < 3; i++)
	{
		Bytes t_other = t_header;
		t_other[i] ^= 1;
		EXPECT_FALSE(IsCompressed(t_other)) << i;
	}
	for (int i = 0; i < 8; i++)
	{
		Bytes t_other = t_header;
		t_other[3] = char(1 << i);
		EXPECT_EQ(IsCompressed(t_other), i < 5) << i;
	}
}

// The parts that a header can have. One with an extra field could not be read.
TEST(filters, gzip_headers)
{
	const Bytes t_plain = "what is in the file, what is in the file";
	const Bytes t_body = Compressed(t_plain).substr(10);
	for (int t_flags = 0; t_flags < 32; t_flags++)
	{
		Bytes t_file = kGzipHeader;
		t_file[3] = char(t_flags);
		if ((t_flags & 4) != 0)
			t_file += Bytes("\x06\x00" "BC\x02\x00\x1b\x00", 8);
		if ((t_flags & 8) != 0)
			t_file += Bytes("name.txt\0", 9);
		if ((t_flags & 16) != 0)
			t_file += Bytes("a comment\0", 10);
		if ((t_flags & 2) != 0)
			t_file += "\x12\x34";
		size_t t_header = t_file.size();
		t_file += t_body;
		EXPECT_EQ(Decompressed(t_file), t_plain) << t_flags;

		// cut off in the header, there is nothing
		for (size_t t_length = 0; t_length < t_header; t_length++)
		{
			Bytes t_got = Decompressed(t_file.substr(0, t_length));
			EXPECT_TRUE(t_got == "refused" || t_got == "") << t_flags << " " << t_length;
		}
	}
	// the extra field is longer than the file
	Bytes t_file = kGzipHeader + Bytes("\xff\xff") + t_body;
	t_file[3] = 4;
	EXPECT_EQ(Decompressed(t_file), "refused");
}

// How much there is, is what comes out, and not what the last bytes say
TEST(filters, gzip_with_something_behind_it)
{
	const Bytes t_plain = "one, two, three, one, two, three";
	const Bytes t_file = Compressed(t_plain);
	for (const Bytes& t_behind : { Bytes("\0", 1), Bytes(4, '\0'), Bytes(512, '\0'), Bytes("\x01\0\0\0", 4), Bytes("something else"),
			Bytes(20, '\xff'), kGzipHeader, kGzipHeader + "nothing that was compressed" })
		EXPECT_EQ(Decompressed(t_file + t_behind), t_plain) << t_behind.size();

	// one more file is one more part of it
	Bytes t_more = Compressed(" and four");
	EXPECT_EQ(Decompressed(t_file + t_more), t_plain + " and four");
	EXPECT_EQ(Decompressed(t_more + t_file + Compressed("") + t_more), " and four" + t_plain + " and four");
	Bytes t_long(100000, 'x');
	EXPECT_TRUE(Decompressed(Compressed(t_long) + t_file) == t_long + t_plain);
	EXPECT_TRUE(Decompressed(t_file + Compressed(t_long) + "?") == t_plain + t_long);
	EXPECT_EQ(Decompressed(Compressed("") + t_file), t_plain);
}

TEST(filters, gzip_that_is_damaged)
{
	Numbers t_numbers(3);
	Bytes t_plain;
	for (int i = 0; i < 300; i++)
		t_plain += "word" + std::to_string(t_numbers.below(100)) + " ";
	const Bytes t_file = Compressed(t_plain);

	// cut off, it gives what is there
	size_t t_last = 0;
	for (size_t t_length = 18; t_length < t_file.size(); t_length++)
	{
		Bytes t_got = Decompressed(t_file.substr(0, t_length));
		ASSERT_EQ(t_got, t_plain.substr(0, t_got.size())) << t_length;
		ASSERT_GE(t_got.size(), t_last) << t_length;
		t_last = t_got.size();
	}
	EXPECT_EQ(t_last, t_plain.size());

	// with a wrong byte or two it is refused, or gives something
	for (int i = 0; i < 20000; i++)
	{
		Bytes t_damaged = t_file;
		for (int j = t_numbers.below(2); j >= 0; j--)
			t_damaged[t_numbers.below(uindex_t(t_damaged.size()))] = char(t_numbers.below(256));
		ASSERT_LE(Decompressed(t_damaged).size(), t_file.size() * 1032) << i;
	}

	// the checksum isn't looked at
	Bytes t_wrong = t_file;
	t_wrong[t_wrong.size() - 8] ^= 1;
	EXPECT_EQ(Decompressed(t_wrong), t_plain);

	EXPECT_EQ(Decompressed(""), "refused");
	EXPECT_EQ(Decompressed("abc"), "refused");
	EXPECT_EQ(Decompressed("neither short nor compressed, nor a header"), "refused");
}

////////////////////////////////////////////////////////////////////////////////

static Bytes UrlDecoded(const Bytes& p_chars)
{
	MCAutoStringRef t_text, t_decoded;
	MakeText(p_chars, &t_text);
	EXPECT_TRUE(MCFiltersUrlDecode(*t_text, &t_decoded));
	return CharsOf(*t_decoded);
}

static Bytes UrlEncoded(const Bytes& p_chars)
{
	MCAutoStringRef t_text, t_encoded;
	MakeText(p_chars, &t_text);
	EXPECT_TRUE(MCFiltersUrlEncode(*t_text, &t_encoded));
	return CharsOf(*t_encoded);
}

TEST(filters, urls)
{
	EXPECT_EQ(UrlEncoded("a b+c/d?e=f&g*h-i.j_k~"), "a+b%2Bc%2Fd%3Fe%3Df%26g*h-i.j_k%7E");
	EXPECT_EQ(UrlDecoded("a+b%2Bc%2fd%3Fe%3Df%26g*h-i.j_k%7E"), "a b+c/d?e=f&g*h-i.j_k~");
	// a line end is two characters there, and one here
	EXPECT_EQ(UrlEncoded("1\n2"), "1%0D%0A2");
	EXPECT_EQ(UrlDecoded("1%0D%0A2\r\n3\r4"), "1\n2\n3\n4");

	// each character comes back, but for the return
	for (int i = 1; i < 128; i++)
		if (i != 13)
			EXPECT_EQ(UrlDecoded(UrlEncoded(Bytes(3, char(i)))), Bytes(3, char(i))) << i;
	EXPECT_EQ(UrlEncoded(""), "");
	EXPECT_EQ(UrlDecoded(""), "");
	EXPECT_EQ(UrlEncoded(Bytes(1000, '/')).size(), 3000u);

	// letters are written as UTF-8
	unichar_t t_accent = 0xe9;
	MCAutoStringRef t_text, t_encoded, t_decoded;
	ASSERT_TRUE(MCStringCreateWithChars(&t_accent, 1, &t_text));
	ASSERT_TRUE(MCFiltersUrlEncode(*t_text, &t_encoded));
	EXPECT_EQ(CharsOf(*t_encoded), "%C3%A9");
	ASSERT_TRUE(MCFiltersUrlDecode(*t_encoded, &t_decoded));
	EXPECT_TRUE(MCStringIsEqualTo(*t_decoded, *t_text, kMCStringOptionCompareExact));
}

// A digit that is missing at the end is a 0. What is behind the end was read.
TEST(filters, urls_that_end_too_early)
{
	EXPECT_EQ(UrlDecoded("5%"), Bytes("5\0", 2));
	EXPECT_EQ(UrlDecoded("5%4"), "5@");
	EXPECT_EQ(UrlDecoded("%zz"), Bytes("\0", 1));
	EXPECT_EQ(UrlDecoded("\r"), "\n");
}
