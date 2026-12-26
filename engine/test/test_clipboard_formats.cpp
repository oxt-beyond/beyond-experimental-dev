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

#include "gtest/gtest.h"

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "mcio.h"
#include "osspec.h"

#include "clipboardformats.h"
#include "imagebitmap.h"
#include "imageloader.h"

#include <string>
#include <vector>

////////////////////////////////////////////////////////////////////////////////

// The forms in which files, web pages and pictures go from one program to another
// (clipboardformats.h): what other programs get, and what is made of what they give,
// damaged or not

namespace
{

std::string bytes_of(MCDataRef p_data)
{
	return std::string((const char *)MCDataGetBytePtr(p_data), MCDataGetLength(p_data));
}

// (in memory of its own, so that a checker finds what is read beyond its end)
MCDataRef data_of(const std::string& p_bytes)
{
	MCDataRef t_data = nil;
	EXPECT_TRUE(MCDataCreateWithBytes((const byte_t *)p_bytes.data(), p_bytes.size(), t_data));
	return t_data;
}

std::string text_of(MCStringRef p_string)
{
	MCAutoStringRefAsUTF8String t_utf8;
	EXPECT_TRUE(t_utf8.Lock(p_string));
	return std::string(*t_utf8, t_utf8.Size());
}

MCStringRef string_of(const std::string& p_text)
{
	MCStringRef t_string = nil;
	EXPECT_TRUE(MCStringCreateWithBytes((const byte_t *)p_text.data(), p_text.size(), kMCStringEncodingUTF8, false, t_string));
	return t_string;
}

// What each kind of function gives, or "(false)"

std::string call(bool (*p_function)(MCStringRef, MCDataRef&), const std::string& p_text)
{
	MCAutoStringRef t_text;
	t_text.Give(string_of(p_text));
	MCAutoDataRef t_data;
	return p_function(*t_text, &t_data) ? bytes_of(*t_data) : "(false)";
}

std::string call(bool (*p_function)(MCDataRef, MCStringRef&), const std::string& p_bytes)
{
	MCAutoDataRef t_data;
	t_data.Give(data_of(p_bytes));
	MCAutoStringRef t_text;
	return p_function(*t_data, &t_text) ? text_of(*t_text) : "(false)";
}

std::string call(bool (*p_function)(MCDataRef, MCDataRef&), const std::string& p_bytes)
{
	MCAutoDataRef t_data, t_result;
	t_data.Give(data_of(p_bytes));
	return p_function(*t_data, &t_result) ? bytes_of(*t_result) : "(false)";
}

// (with the NULs that are in it)
template <size_t N>
std::string all(const char (&p_text)[N])
{
	return std::string(p_text, N - 1);
}

std::string number(uint32_t p_number, int p_size = 4)
{
	std::string t_bytes;
	for (int i = 0; i < p_size; i++)
		t_bytes += char(p_number >> 8 * i);
	return t_bytes;
}

std::string utf16(const std::string& p_ascii)
{
	std::string t_bytes;
	for (char t_char : p_ascii)
		(t_bytes += t_char) += '\0';
	return t_bytes;
}

class clipboard_formats : public ::testing::Test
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

////////////////////////////////////////////////////////////////////////////////

TEST_F(clipboard_formats, files_as_uris)
{
	EXPECT_EQ("", call(MCClipboardFilesToURIList, ""));
	EXPECT_EQ("file:///a/b.txt\r\n", call(MCClipboardFilesToURIList, "/a/b.txt"));
	EXPECT_EQ("file:///one%20file.txt\r\nfile:///a%2Bb%25%23.txt\r\n",
			call(MCClipboardFilesToURIList, "/one file.txt\n/a+b%#.txt"));
	EXPECT_EQ("file:///caf%C3%A9/%E6%97%A5-_.*%7E\r\n", call(MCClipboardFilesToURIList, "/caf\xC3\xA9/\xE6\x97\xA5-_.*~"));
	// (an empty line is no file)
	EXPECT_EQ("file:///a\r\nfile:///b\r\n", call(MCClipboardFilesToURIList, "\n/a\n\n/b\n"));
}

TEST_F(clipboard_formats, files_from_uris)
{
	EXPECT_EQ("", call(MCClipboardFilesFromURIList, ""));
	EXPECT_EQ("/one file.txt\n/a+b%#.txt", call(MCClipboardFilesFromURIList, "file:///one%20file.txt\r\nfile:///a+b%25%23.txt\r\n"));
	EXPECT_EQ("/caf\xC3\xA9", call(MCClipboardFilesFromURIList, "file:///caf%C3%A9"));
	EXPECT_EQ("/caf\xC3\xA9", call(MCClipboardFilesFromURIList, "file:///caf%c3%a9\n"));
	// Comments, line feeds alone, and what is no file
	EXPECT_EQ("/a\n/b\nhttps://a.b/c d", call(MCClipboardFilesFromURIList, "#files\r\nfile:///a\nfile:///b\n\nhttps://a.b/c%20d"));
	// The name of a computer
	EXPECT_EQ("/a", call(MCClipboardFilesFromURIList, "file://localhost/a\r\n"));
	EXPECT_EQ("/b", call(MCClipboardFilesFromURIList, "file://name\r\nfile://\r\nfile://other.example/b\r\n"));
	// Encoded more than it should be, and less
	EXPECT_EQ("/a b", call(MCClipboardFilesFromURIList, "file://%2Fa%20b"));
	EXPECT_EQ("/100%\n/5%.txt\n/%zz%", call(MCClipboardFilesFromURIList, "file:///100%\nfile:///5%.txt\nfile:///%zz%"));
}

TEST_F(clipboard_formats, files_to_be_copied)
{
	EXPECT_EQ(all("copy\nfile:///a%20b\nfile:///c\0"), call(MCClipboardURIListToCopiedFiles, "file:///a%20b\r\nfile:///c\r\n"));
	EXPECT_EQ(all("copy\0"), call(MCClipboardURIListToCopiedFiles, ""));
}

TEST_F(clipboard_formats, a_file_as_a_url)
{
	EXPECT_EQ("file:///one%20file%2B.txt", call(MCClipboardFileToURL, "/one file+.txt"));
	EXPECT_EQ("/one file+.txt", call(MCClipboardFileFromURL, "file:///one%20file+.txt"));
	EXPECT_EQ("/caf\xC3\xA9", call(MCClipboardFileFromURL, "file:///caf%C3%A9"));
	// The Mac gives the path itself for what another program has copied
	EXPECT_EQ("/a+b%20c/caf\xC3\xA9", call(MCClipboardFileFromURL, "/a+b%20c/caf\xC3\xA9"));
	EXPECT_EQ("", call(MCClipboardFileFromURL, ""));
}

////////////////////////////////////////////////////////////////////////////////

std::string drop_files(const std::string& p_paths, uint32_t p_is_utf16 = 1, uint32_t p_offset = 20)
{
	return number(p_offset) + number(0) + number(0) + number(0) + number(p_is_utf16) + p_paths;
}

TEST_F(clipboard_formats, files_for_windows)
{
	EXPECT_EQ(drop_files(utf16(all("C:\\a b\\c+d.txt\0\0"))), call(MCClipboardFilesToDropFiles, "C:/a b/c+d.txt"));
	EXPECT_EQ(drop_files(utf16(all("\\\\server\\a\0C:\\b\0\0"))), call(MCClipboardFilesToDropFiles, "//server/a\nC:\\b"));
	EXPECT_EQ(drop_files("\xE9" + std::string(5, 0)), call(MCClipboardFilesToDropFiles, "\xC3\xA9"));
	// (Two NULs one after the other end the list)
	EXPECT_EQ(drop_files(utf16(all("a\0b\0\0"))), call(MCClipboardFilesToDropFiles, "\na\n\nb\n"));
	EXPECT_EQ(drop_files(utf16(all("\0\0"))), call(MCClipboardFilesToDropFiles, ""));
}

TEST_F(clipboard_formats, files_from_windows)
{
	EXPECT_EQ("C:\\a b\\c.txt\nC:\\d", call(MCClipboardFilesFromDropFiles, drop_files(utf16(all("C:\\a b\\c.txt\0C:\\d\0\0")))));
	EXPECT_EQ("a\nb", call(MCClipboardFilesFromDropFiles, drop_files(all("a\0b\0\0"), 0)));
	// Something may come between the structure and the paths, and after them
	EXPECT_EQ("a", call(MCClipboardFilesFromDropFiles, drop_files(all("----") + utf16(all("a\0\0c\0")), 1, 24)));
	EXPECT_EQ("", call(MCClipboardFilesFromDropFiles, drop_files(utf16(all("\0\0")))));
}

TEST_F(clipboard_formats, files_from_windows_that_are_cut_short)
{
	std::string t_whole = drop_files(utf16(all("ab\0c\0\0")));
	for (size_t i = 0; i <= t_whole.size(); i++)
	{
		size_t t_chars = i < 20 ? 0 : (i - 20) / 2;
		EXPECT_EQ(std::string("ab\nc").substr(0, t_chars == 3 ? 2 : MCMin(t_chars, size_t(4))),
				call(MCClipboardFilesFromDropFiles, t_whole.substr(0, i))) << i;
	}
	EXPECT_EQ("", call(MCClipboardFilesFromDropFiles, drop_files(utf16(all("a\0\0")), 1, 0xFFFFFFFF)));
	EXPECT_EQ("abc", call(MCClipboardFilesFromDropFiles, drop_files("abc", 0)));
}

////////////////////////////////////////////////////////////////////////////////

TEST_F(clipboard_formats, a_web_page_for_windows)
{
	std::string t_data = call(MCClipboardHTMLToWindows, "<b>caf\xC3\xA9</b>");
	EXPECT_EQ("Version:0.9\r\nStartHTML:0000000105\r\nEndHTML:0000000183\r\n"
			"StartFragment:0000000138\r\nEndFragment:0000000150\r\n"
			"<html><body><!--StartFragment --><b>caf\xC3\xA9</b><!--EndFragment --></body></html>", t_data);
	EXPECT_EQ("<b>caf\xC3\xA9</b>", t_data.substr(138, 150 - 138));
	EXPECT_EQ(183u, t_data.size());
	EXPECT_EQ(t_data.substr(105), call(MCClipboardHTMLFromWindows, t_data));
}

// The header of a program, and the page behind it. A "%" in the header stands for
// where one of p_parts starts, and the next one for where it ends.
std::string web_page(std::string p_header, const std::vector<std::string>& p_parts, const std::string& p_page)
{
	const std::string t_digits = "000000";
	for (size_t t_at; (t_at = p_header.find('%')) != std::string::npos;)
		p_header.replace(t_at, 1, t_digits);

	size_t t_at = 0;
	for (const std::string& t_part : p_parts)
		for (size_t t_offset : { p_page.find(t_part), p_page.find(t_part) + t_part.size() })
		{
			std::string t_number = std::to_string(p_header.size() + t_offset);
			t_at = p_header.find(t_digits, t_at) + t_digits.size();
			p_header.replace(t_at - t_number.size(), t_number.size(), t_number);
		}
	return p_header + p_page;
}

TEST_F(clipboard_formats, a_web_page_from_windows)
{
	std::string t_page = "<html><body><!--StartFragment-->x: <i>y</i><!--EndFragment--></body></html>";
	// As browsers write it, with more lines, and with a NUL at the end
	EXPECT_EQ(t_page, call(MCClipboardHTMLFromWindows, web_page("Version:0.9\r\nStartHTML:%\r\nEndHTML:%\r\n"
			"StartFragment:%\r\nEndFragment:%\r\nSourceURL:https://a.b/\r\n", { t_page, "x: <i>y</i>" }, t_page + '\0')));
	// The names are of any case, and the lines end with any end
	EXPECT_EQ("abc", call(MCClipboardHTMLFromWindows, web_page("starthtml:%\nENDHTML: %\r", { "abc" }, "abc")));
}

// (There was nothing then)
TEST_F(clipboard_formats, a_part_of_a_web_page_from_windows)
{
	EXPECT_EQ("<i>y</i>", call(MCClipboardHTMLFromWindows, web_page("Version:1.0\r\nStartHTML:-1\r\nEndHTML:-1\r\n"
			"StartFragment:%\r\nEndFragment:%\r\n", { "<i>y</i>" }, "<b><i>y</i></b>")));
	EXPECT_EQ("<i>", call(MCClipboardHTMLFromWindows, web_page("StartFragment:%\nEndFragment:%\n", { "<i>" }, "<b><i></i></b>")));
	EXPECT_EQ("<i>y</i>", call(MCClipboardHTMLFromWindows, "Version:0.9\r\nStartHTML:900\r\nEndHTML:800\r\n<i>y</i>"));
	EXPECT_EQ("<i>y</i>", call(MCClipboardHTMLFromWindows, all("<i>y</i>\0")));
	EXPECT_EQ("", call(MCClipboardHTMLFromWindows, ""));
}

TEST_F(clipboard_formats, a_web_page_from_windows_that_is_cut_short)
{
	std::string t_whole = call(MCClipboardHTMLToWindows, "<b>c</b>");
	for (size_t i = 0; i <= t_whole.size(); i++)
	{
		std::string t_html = call(MCClipboardHTMLFromWindows, t_whole.substr(0, i));
		if (i > 105)
		{
			EXPECT_EQ(t_whole.substr(105, i - 105), t_html) << i;
		}
	}
	EXPECT_EQ("ab", call(MCClipboardHTMLFromWindows, "EndHTML:99999999999999999999\nStartHTML:42\nab"));
}

TEST_F(clipboard_formats, a_web_page_in_utf_16)
{
	EXPECT_EQ("<b>", call(MCClipboardHTMLToUTF8, utf16("<b>")));
	EXPECT_EQ("<b>", call(MCClipboardHTMLToUTF8, "\xFF\xFE" + utf16("<b>")));
	EXPECT_EQ("<b>", call(MCClipboardHTMLToUTF8, all("\0<\0b\0>")));
	EXPECT_EQ("<b>", call(MCClipboardHTMLToUTF8, all("\xFE\xFF\0<\0b\0>")));
	EXPECT_EQ("\xE6\x97\xA5", call(MCClipboardHTMLToUTF8, "\xFF\xFE\xE5\x65"));
	// (half a character at its end)
	EXPECT_EQ("<b>", call(MCClipboardHTMLToUTF8, utf16("<b>") + "x"));

	for (const std::string& t_utf8 : { std::string(), std::string("<"), std::string("<b>caf\xC3\xA9</b>"), std::string("\xEF\xBB\xBF<b>") })
		EXPECT_EQ(t_utf8, call(MCClipboardHTMLToUTF8, t_utf8));
}

////////////////////////////////////////////////////////////////////////////////

// A bitmap of Windows: 2 x 1 pixels, with a header of p_header_size bytes
std::string bitmap(uint32_t p_header_size, uint32_t p_bits, uint32_t p_compression, const std::string& p_rest, uint32_t p_colours = 0)
{
	std::string t_header = number(p_header_size) + number(2) + number(1) + number(1, 2) + number(p_bits, 2)
			+ number(p_compression) + number(0) + number(0) + number(0) + number(p_colours) + number(0);
	if (p_header_size > 40)
		t_header += number(0xFF0000) + number(0xFF00) + number(0xFF) + number(0xFF000000);
	t_header.resize(p_header_size);
	return t_header + p_rest;
}

std::string bmp(uint32_t p_pixels, const std::string& p_bitmap)
{
	return "BM" + number(14 + p_bitmap.size()) + number(0) + number(p_pixels) + p_bitmap;
}

const std::string kTwoPixels = "\x01\x02\x03\xFF\x04\x05\x06\xFF";

TEST_F(clipboard_formats, a_bitmap_is_a_bmp_without_its_first_bytes)
{
	std::string t_bitmap = bitmap(40, 32, 0, kTwoPixels);
	EXPECT_EQ(t_bitmap, call(MCClipboardBitmapFromBMP, bmp(54, t_bitmap)));
	EXPECT_EQ(bmp(54, t_bitmap), call(MCClipboardBitmapToBMP, t_bitmap));

	EXPECT_EQ("(false)", call(MCClipboardBitmapFromBMP, ""));
	EXPECT_EQ("(false)", call(MCClipboardBitmapFromBMP, "BM34567890123"));
	EXPECT_EQ("(false)", call(MCClipboardBitmapFromBMP, "\x89PNG and some more bytes"));
}

// The pixels were said to be behind a header of 124 bytes, whatever was there
TEST_F(clipboard_formats, where_the_pixels_of_a_bitmap_are)
{
	auto t_pixels = [](const std::string& p_bitmap)
	{
		std::string t_bmp = call(MCClipboardBitmapToBMP, p_bitmap);
		EXPECT_EQ(p_bitmap, t_bmp.substr(14));
		return t_bmp.substr(10, 4);
	};
	EXPECT_EQ(number(14 + 124), t_pixels(bitmap(124, 32, 0, kTwoPixels)));
	EXPECT_EQ(number(14 + 124), t_pixels(bitmap(124, 32, 3, kTwoPixels)));
	EXPECT_EQ(number(14 + 108), t_pixels(bitmap(108, 24, 0, "abcdef--")));
	// The masks behind a short header
	EXPECT_EQ(number(14 + 40 + 12), t_pixels(bitmap(40, 32, 3, number(0xFF0000) + number(0xFF00) + number(0xFF) + kTwoPixels)));
	EXPECT_EQ(number(14 + 40 + 16), t_pixels(bitmap(40, 32, 6, std::string(16, 'm') + kTwoPixels)));
	// The colours of the palette
	EXPECT_EQ(number(14 + 40 + 8), t_pixels(bitmap(40, 1, 0, std::string(8, 'c') + "\x40---")));
	EXPECT_EQ(number(14 + 40 + 1024), t_pixels(bitmap(40, 8, 0, std::string(1024, 'c') + "\1\2--")));
	EXPECT_EQ(number(14 + 40 + 12), t_pixels(bitmap(40, 8, 0, std::string(12, 'c') + "\1\2--", 3)));
	// OS/2's
	EXPECT_EQ(number(14 + 12), t_pixels(number(12) + number(2, 2) + number(1, 2) + number(1, 2) + number(24, 2) + "abcdef--"));
	EXPECT_EQ(number(14 + 12 + 6), t_pixels(number(12) + number(2, 2) + number(1, 2) + number(1, 2) + number(1, 2) + "ccccc" + "c\x40---"));
}

TEST_F(clipboard_formats, masks_that_come_twice)
{
	std::string t_masks = number(0xFF0000) + number(0xFF00) + number(0xFF);
	std::string t_bitmap = bitmap(124, 32, 3, kTwoPixels);
	EXPECT_EQ(bmp(138, t_bitmap), call(MCClipboardBitmapToBMP, bitmap(124, 32, 3, t_masks + kTwoPixels)));
	// (as pixels, if the header does not say that it has masks)
	EXPECT_EQ(bmp(138, bitmap(124, 32, 0, t_masks)), call(MCClipboardBitmapToBMP, bitmap(124, 32, 0, t_masks)));
}

TEST_F(clipboard_formats, what_is_no_bitmap)
{
	EXPECT_EQ("(false)", call(MCClipboardBitmapToBMP, ""));
	EXPECT_EQ("(false)", call(MCClipboardBitmapToBMP, number(16) + std::string(60, 'x')));
	EXPECT_EQ("(false)", call(MCClipboardBitmapToBMP, number(0xFFFFFFFF) + std::string(60, 'x')));
	// Cut short in its header, or in its palette
	std::string t_bitmap = bitmap(40, 1, 0, std::string(8, 'c') + "\x40---");
	for (size_t i = 0; i < 48; i++)
		EXPECT_EQ("(false)", call(MCClipboardBitmapToBMP, t_bitmap.substr(0, i))) << i;
	EXPECT_EQ("(false)", call(MCClipboardBitmapToBMP, bitmap(40, 32, 0, kTwoPixels, 0xFFFFFFFF)));
}

TEST_F(clipboard_formats, a_bitmap_of_a_picture)
{
	// 2 x 2 pixels, with a third one in each row that is not of the picture
	uint32_t t_pixels[] = { 0xFF010203, 0x80040506, 0xEEEEEEEE, 0x00000000, 0xFF070809, 0xEEEEEEEE };
	MCImageBitmap t_picture = { 2, 2, 12, t_pixels, true, true };
	MCAutoDataRef t_bitmap, t_bmp;
	ASSERT_TRUE(MCClipboardBitmapFromImage(&t_picture, &t_bitmap));
	std::string t_bytes = bytes_of(*t_bitmap);
	ASSERT_EQ(124u + 16, t_bytes.size());
	EXPECT_EQ(number(124) + number(2) + number(2) + number(1, 2) + number(32, 2) + std::string(24, 0)
			+ number(0xFF0000) + number(0xFF00) + number(0xFF) + number(0xFF000000) + " niW", t_bytes.substr(0, 60));
	EXPECT_EQ(std::string(64, 0), t_bytes.substr(60, 64));
	// (the lowest row first)
	EXPECT_EQ(number(0) + number(0xFF070809) + number(0xFF010203) + number(0x80040506), t_bytes.substr(124));

	// and the engine reads it again
	ASSERT_TRUE(MCClipboardBitmapToBMP(*t_bitmap, &t_bmp));
	EXPECT_EQ(bmp(138, t_bytes), bytes_of(*t_bmp));
}

}

////////////////////////////////////////////////////////////////////////////////
