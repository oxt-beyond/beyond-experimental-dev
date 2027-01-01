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

// (the engine of a server draws no text)
#if defined(_WINDOWS_DESKTOP) && !defined(MODE_SERVER)

#include "graphics.h"
#include "graphics_util.h"

#include <algorithm>
#include <string>
#include <vector>

// Of Skia's own (SkGraphics.h), which the engine's files do not see: how many sets of letters
// it keeps, each of one typeface, size and way to draw them
class SkGraphics
{
public:
	static int GetFontCacheCountUsed();
};

////////////////////////////////////////////////////////////////////////////////

namespace
{

class TextOnWindows : public ::testing::Test
{
protected:
	enum { kWidth = 200, kHeight = 40 };

	typedef std::vector<uint32_t> Picture;

	void SetUp() override
	{
		ASSERT_TRUE(OXTInitialize());
		OXTGraphicsInitialize();
		m_pixels . resize(kWidth * kHeight);
		// (as a window is drawn: with nothing to be seen through it)
		ASSERT_TRUE(OXTGContextCreateWithPixels(kWidth, kHeight, kWidth * sizeof(uint32_t), &m_pixels[0], false, m_context));
		OXTGContextSetFillRGBAColor(m_context, 0.0f, 0.0f, 0.0f, 1.0f);
	}

	void TearDown() override
	{
		OXTGContextRelease(m_context);
		for (HFONT t_font : m_fonts)
			DeleteObject(t_font);
		OXTGraphicsFinalize();
		OXTFinalize();
	}

	OXTGFont font(const wchar_t *p_name, uint16_t p_size, int p_weight = FW_NORMAL, bool p_italic = false)
	{
		OXTGFont t_font;
		t_font . fid = CreateFontW(-p_size, 0, 0, 0, p_weight, p_italic, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
			CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH, p_name);
		EXPECT_NE(t_font . fid, nullptr);
		t_font . size = p_size;
		m_fonts . push_back((HFONT)t_font . fid);
		return t_font;
	}

	// What a text looks like
	Picture draw(const wchar_t *p_text, const OXTGFont& p_font)
	{
		std::fill(m_pixels . begin(), m_pixels . end(), 0xFFFFFFFF);
		OXTGContextDrawPlatformText(m_context, (const unichar_t *)p_text, (uindex_t)(wcslen(p_text) * sizeof(unichar_t)),
			OXTGPointMake(5.0f, 25.0f), p_font, false);
		return m_pixels;
	}

	OXTGContextRef m_context = nil;
	Picture m_pixels;
	std::vector<HFONT> m_fonts;
};

}  // namespace

// Each text made its letters anew, and what was made of each stayed beside the others'
TEST_F(TextOnWindows, LettersAreMadeOnce)
{
	OXTGFont t_font = font(L"Tahoma", 14), t_bold = font(L"Tahoma", 14, FW_BOLD), t_large = font(L"Tahoma", 20);
	Picture t_empty = draw(L"", t_font);
	Picture t_plain_words = draw(L"some words", t_font);
	int t_first = SkGraphics::GetFontCacheCountUsed();
	Picture t_bold_words = draw(L"some words", t_bold);
	int t_second = SkGraphics::GetFontCacheCountUsed();
	Picture t_large_words = draw(L"some words", t_large);
	int t_third = SkGraphics::GetFontCacheCountUsed();
	// (each is drawn with letters of its own)
	EXPECT_NE(t_plain_words, t_empty);
	EXPECT_NE(t_bold_words, t_plain_words);
	EXPECT_NE(t_large_words, t_plain_words);
	EXPECT_GT(t_first, 0);
	EXPECT_GT(t_second, t_first);
	EXPECT_GT(t_third, t_second);

	for (int i = 0; i < 100; i++)
	{
		EXPECT_EQ(draw(L"some words", t_font), t_plain_words);
		EXPECT_EQ(draw(L"some words", t_bold), t_bold_words);
		EXPECT_EQ(draw(L"some words", t_large), t_large_words);
	}
	EXPECT_EQ(SkGraphics::GetFontCacheCountUsed(), t_third);
}

// (64 typefaces are kept, and these are 80, with one more for the Hebrew letters of some)
TEST_F(TextOnWindows, MoreFontsThanAreKeptLookAsTheyDid)
{
	std::vector<OXTGFont> t_fonts;
	std::vector<Picture> t_pictures;
	for (const wchar_t *t_name : { L"Tahoma", L"Arial", L"Times New Roman", L"Courier New", L"Verdana", L"Georgia",
			L"Segoe UI", L"Consolas", L"Calibri", L"Cambria", L"Candara", L"Corbel", L"Constantia", L"Impact",
			L"Trebuchet MS", L"Comic Sans MS", L"Lucida Console", L"Palatino Linotype", L"Franklin Gothic Medium", L"Sylfaen" })
		for (int t_style = 0; t_style < 4; t_style++)
		{
			t_fonts . push_back(font(t_name, 14, (t_style & 1) != 0 ? FW_BOLD : FW_NORMAL, (t_style & 2) != 0));
			t_pictures . push_back(draw(L"some words \x05D0\x05D1", t_fonts . back()));
		}
	for (int i = 0; i < 2; i++)
		for (size_t j = 0; j < t_fonts . size(); j++)
			EXPECT_EQ(draw(L"some words \x05D0\x05D1", t_fonts[j]), t_pictures[j]) << j;
}

// What is kept of a font file holds the file too, and whoever takes it out of use may want to
// delete it
TEST_F(TextOnWindows, AFontFileThatIsTakenOutOfUseIsGivenBack)
{
	// (a family of files comes before the system's own of that name, and this one has only
	// bold letters)
	wchar_t t_folder[MAX_PATH], t_windows[MAX_PATH];
	ASSERT_NE(GetTempPathW(MAX_PATH, t_folder), 0u);
	ASSERT_NE(GetWindowsDirectoryW(t_windows, MAX_PATH), 0u);
	std::wstring t_file = std::wstring(t_folder) + L"oxt-test-" + std::to_wstring(GetCurrentProcessId()) + L".ttf";
	ASSERT_TRUE(CopyFileW((std::wstring(t_windows) + L"\\Fonts\\tahomabd.ttf") . c_str(), t_file . c_str(), FALSE));
	OXTAutoStringRef t_path;
	ASSERT_TRUE(OXTStringCreateWithWString(t_file . c_str(), &t_path));

	OXTGFont t_font = font(L"Tahoma", 14);
	Picture t_plain_words = draw(L"some words", t_font);
	ASSERT_TRUE(OXTGFontAddPlatformFileResource(*t_path));
	EXPECT_NE(draw(L"some words", t_font), t_plain_words);
	ASSERT_TRUE(OXTGFontRemovePlatformFileResource(*t_path));
	EXPECT_EQ(draw(L"some words", t_font), t_plain_words);
	EXPECT_TRUE(DeleteFileW(t_file . c_str())) << GetLastError();
}

////////////////////////////////////////////////////////////////////////////////

#endif
