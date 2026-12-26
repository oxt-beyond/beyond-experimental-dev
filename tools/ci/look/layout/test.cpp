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

#if defined(_WIN32) && !defined(MODE_SERVER)

#include "globdefs.h"
#include "textlayout.h"

#include <usp10.h>

#include <math.h>
#include <string.h>

#include <algorithm>
#include <iterator>
#include <string>
#include <vector>

////////////////////////////////////////////////////////////////////////////////

// The text of a PDF that is printed on Windows is laid out by w32textlayout.cpp:
// which glyphs of which fonts there are, and where each one stands. cairo, which
// writes the PDF, takes only clusters that go one way and that have every glyph,
// and the glyphs have to stand where Windows puts them. For the second, the text
// is drawn both ways here, as large as it is laid out, and the dots are counted
// that are not the same.

namespace
{

struct Text
{
	const char *name;
	const wchar_t *text;
};

const Text kTexts[] =
{
	{"latin", L"Plain words, 123"},
	{"latin with a mark", L"e\u0301 a\u0308x"},
	{"a hebrew word", L"\u05e9\u05dc\u05d5\u05dd"},
	{"two hebrew words", L"\u05e9\u05dc\u05d5\u05dd \u05e2\u05d5\u05dc\u05dd"},
	{"a hebrew label with a number", L"\u05e9\u05dc\u05d5\u05dd \u05e2\u05d5\u05dc\u05dd 123 \u05d0\u05d1\u05d2"},
	{"hebrew between blanks", L" \u05d0\u05d1\u05d2 \u05e9\u05dc\u05d5\u05dd \u05e2\u05d5\u05dc\u05dd "},
	{"hebrew with points", L"\u05e9\u05c1\u05b8\u05dc\u05d5\u05b9\u05dd"},
	{"hebrew that ends with a point", L"\u05d1\u05b0\u05bc \u05e9\u05c1\u05b8"},
	{"hebrew with points and a number", L"\u05e9\u05c1\u05b8\u05dc\u05d5\u05b9\u05dd 12 \u05d1\u05b0\u05bc\u05e8\u05b5\u05d0"},
	{"hebrew with brackets", L"\u05e9\u05dc\u05d5\u05dd (\u05d0\u05d1) 5% \u05d2"},
	{"latin in hebrew", L"\u05d0\u05d1 abc \u05d2\u05d3"},
	{"hebrew and arabic in latin", L"Abc \u05d0\u05d1\u05d2 def \u0645\u0631 123 ghi"},
	{"an arabic word", L"\u0645\u0631\u062d\u0628\u0627"},
	{"two arabic words", L"\u0645\u0631\u062d\u0628\u0627 \u0628\u0627\u0644\u0639\u0627\u0644\u0645"},
	{"two arabic ligatures", L"\u0644\u0627 \u0644\u0623"},
	{"an arabic label with a number", L"\u0645\u0631\u062d\u0628\u0627 \u0628\u0627\u0644\u0639\u0627\u0644\u0645 123 \u0644\u0627"},
	{"arabic between blanks", L" \u0644\u0627 \u0645\u0631\u062d\u0628\u0627 \u0628\u0627\u0644\u0639\u0627\u0644\u0645 "},
	{"arabic with marks", L"\u0645\u064f\u062d\u064e\u0645\u0651\u064e\u062f"},
	{"arabic with marks and a number", L"\u0645\u064f\u062d\u064e\u0645\u0651\u064e\u062f 12 \u062b\u064f\u0645\u0651\u064e"},
	{"thai", L"\u0e2a\u0e27\u0e31\u0e2a\u0e14\u0e35 \u0e19\u0e49\u0e33 \u0e17\u0e35\u0e48"},
	{"a round bullet", L"\u2022"},
};

// Of these, some or all comes from a font that is none of those below
const Text kTextsOfOtherFonts[] =
{
	{"devanagari", L"\u0928\u092e\u0938\u094d\u0924\u0947 \u0926\u0941\u0928\u093f\u092f\u093e"},
	{"emoji", L"a\U0001f600b \U0001f44d\U0001f3fd \U0001f1ec\U0001f1e7 \u2764\ufe0f c"},
	{"emoji that are joined", L"x \U0001f469\u200d\U0001f4bb y"},
	{"a mark of its own", L"\u00e9 x\u20d7 \u4f60 \u2713 y"},
};

// Fonts of every Windows. The first four have Hebrew and Arabic letters, and
// some of the others have not, so that those come from another font. Tahoma has
// Thai letters.
const wchar_t *kFonts[] =
{
	L"Segoe UI", L"Arial", L"Times New Roman", L"Tahoma",
	L"Georgia", L"Verdana", L"Trebuchet MS", L"Consolas", L"Comic Sans MS",
};

std::vector<Text> AllTexts()
{
	std::vector<Text> t_texts(std::begin(kTexts), std::end(kTexts));
	t_texts.insert(t_texts.end(), std::begin(kTextsOfOtherFonts), std::end(kTextsOfOtherFonts));
	return t_texts;
}

const int kSize = 12;
// What the layout is made at, whatever the size is
const int kLayoutSize = 256;

////////////////////////////////////////////////////////////////////////////////

class Font
{
public:
	Font(const wchar_t *p_name, int p_size)
	{
		handle = CreateFontW(-p_size, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
							 NONANTIALIASED_QUALITY, 0, p_name);
	}
	~Font() { DeleteObject(handle); }
	Font(const Font&) = delete;
	Font& operator=(const Font&) = delete;

	// Whether it is on this computer, and has each character of a text
	bool Has(const wchar_t *p_name, const wchar_t *p_text) const
	{
		HDC t_dc = CreateCompatibleDC(NULL);
		HGDIOBJ t_old = SelectObject(t_dc, handle);
		wchar_t t_name[LF_FACESIZE];
		GetTextFaceW(t_dc, LF_FACESIZE, t_name);
		bool t_has = _wcsicmp(t_name, p_name) == 0;
		std::vector<WORD> t_glyphs(wcslen(p_text));
		if (t_has)
			GetGlyphIndicesW(t_dc, p_text, int(t_glyphs.size()), t_glyphs.data(), GGI_MARK_NONEXISTING_GLYPHS);
		for (WORD t_glyph : t_glyphs)
			t_has = t_has && t_glyph != 0xffff;
		SelectObject(t_dc, t_old);
		DeleteDC(t_dc);
		return t_has;
	}

	HFONT handle;
};

struct Span
{
	std::wstring chars;
	std::vector<uint16_t> clusters;
	std::vector<MCTextLayoutGlyph> glyphs;
	LOGFONTW font;
};

bool CollectSpan(void *p_context, const MCTextLayoutSpan *p_span)
{
	Span t_span;
	t_span.chars.assign((const wchar_t *)p_span->chars, p_span->char_count);
	t_span.clusters.assign(p_span->clusters, p_span->clusters + p_span->char_count);
#ifdef MINE
	if (getenv("SORTED") != NULL)
		MCTextLayoutSortClusters(t_span.clusters.data(), p_span->char_count);
#endif
	t_span.glyphs.assign(p_span->glyphs, p_span->glyphs + p_span->glyph_count);
	GetObjectW((HFONT)p_span->font, sizeof(t_span.font), &t_span.font);
	((std::vector<Span> *)p_context)->push_back(t_span);
	return true;
}

std::vector<Span> LayoutOf(const wchar_t *p_text, const Font& p_font)
{
	MCFontStruct t_font;
	memset(&t_font, 0, sizeof(t_font));
	t_font.fid = MCSysFontHandle(p_font.handle);
	t_font.size = kSize;

	std::vector<Span> t_spans;
#ifdef MINE
	EXPECT_TRUE(MCTextLayout((const unichar_t *)p_text, uint32_t(wcslen(p_text)), &t_font, false, CollectSpan, &t_spans));
#else
	EXPECT_TRUE(MCTextLayout((const unichar_t *)p_text, uint32_t(wcslen(p_text)), &t_font, CollectSpan, &t_spans));
#endif
	return t_spans;
}

// What cairo asks of the clusters, as revpdfprinter hands them on
// (custom_printer_clusters_to_cairo_clusters): empty if it takes them
std::string WrongWithClusters(const Span& p_span)
{
	int t_glyph_count = int(p_span.glyphs.size());
	int t_last = -1;
	bool t_up = false, t_down = false;
	for (uint16_t t_cluster : p_span.clusters)
	{
		if (t_cluster >= t_glyph_count)
			return "a cluster has a glyph that is not there";
		if (t_last >= 0 && t_cluster > t_last)
			t_up = true;
		if (t_last >= 0 && t_cluster < t_last)
			t_down = true;
		t_last = t_cluster;
	}
	if (t_up && t_down)
		return "the clusters go both ways";
	if (!p_span.clusters.empty() && (t_down ? p_span.clusters.back() : p_span.clusters.front()) != 0)
		return "the first glyph is in no cluster";
	return "";
}

bool IsFromRightToLeft(wchar_t p_char)
{
	return p_char >= 0x0590 && p_char < 0x0800;
}

bool IsFromRightToLeft(const Span& p_span)
{
	if (p_span.clusters.front() != p_span.clusters.back())
		return p_span.clusters.front() > p_span.clusters.back();
	return IsFromRightToLeft(p_span.chars[0]);
}

bool HasRightToLeft(const std::wstring& p_text)
{
	return std::any_of(p_text.begin(), p_text.end(), [](wchar_t c) { return IsFromRightToLeft(c); });
}

// The characters from left to right, as they are seen
std::wstring AsSeen(const std::vector<Span>& p_spans)
{
	std::wstring t_seen;
	for (const Span& t_span : p_spans)
	{
		std::wstring t_chars = t_span.chars;
		if (IsFromRightToLeft(t_span))
			std::reverse(t_chars.begin(), t_chars.end());
		t_seen += t_chars;
	}
	return t_seen;
}

////////////////////////////////////////////////////////////////////////////////

// A white picture that text is drawn on in black
class Picture
{
public:
	Picture(int p_width, int p_height)
		: width(p_width), height(p_height)
	{
		dc = CreateCompatibleDC(NULL);
		BITMAPINFO t_info;
		memset(&t_info, 0, sizeof(t_info));
		t_info.bmiHeader.biSize = sizeof(t_info.bmiHeader);
		t_info.bmiHeader.biWidth = width;
		t_info.bmiHeader.biHeight = -height;
		t_info.bmiHeader.biPlanes = 1;
		t_info.bmiHeader.biBitCount = 32;
		void *t_bits = NULL;
		bitmap = CreateDIBSection(dc, &t_info, DIB_RGB_COLORS, &t_bits, NULL, 0);
		dots = (const uint32_t *)t_bits;
		memset(t_bits, 0xff, size_t(width) * height * 4);
		old = SelectObject(dc, bitmap);
		SetBkMode(dc, TRANSPARENT);
		SetTextColor(dc, RGB(0, 0, 0));
	}
	~Picture()
	{
		SelectObject(dc, old);
		DeleteObject(bitmap);
		DeleteDC(dc);
	}
	Picture(const Picture&) = delete;
	Picture& operator=(const Picture&) = delete;

	bool IsBlack(size_t p_dot) const { return (dots[p_dot] & 0xff) < 0x80; }

	int width, height;
	HDC dc;
	HBITMAP bitmap;
	HGDIOBJ old;
	const uint32_t *dots;
};

// The black dots of the text as Windows draws it, and how many of those in one
// of the two pictures are not in the other
struct Dots
{
	long all;
	long unlike;
};

Dots Compare(const wchar_t *p_text, const wchar_t *p_font, const std::vector<Span>& p_spans)
{
	const int t_margin = kLayoutSize;
	int t_length = int(wcslen(p_text));
	int t_width = 2 * t_margin + t_length * kLayoutSize;
	int t_height = 3 * kLayoutSize;
	int t_baseline = 2 * kLayoutSize - kLayoutSize / 4;

	// By Windows
	Picture t_windows(t_width, t_height);
	{
		Font t_font(p_font, kLayoutSize);
		HGDIOBJ t_old = SelectObject(t_windows.dc, t_font.handle);
		TEXTMETRICW t_metrics;
		GetTextMetricsW(t_windows.dc, &t_metrics);
		SetTextAlign(t_windows.dc, TA_LEFT | TA_TOP);
		SCRIPT_STRING_ANALYSIS t_analysis = NULL;
		if (ScriptStringAnalyse(t_windows.dc, p_text, t_length, 0, -1, SSA_FALLBACK | SSA_GLYPHS | SSA_LINK, 0,
								NULL, NULL, NULL, NULL, NULL, &t_analysis) == S_OK)
		{
			ScriptStringOut(t_analysis, t_margin, t_baseline - t_metrics.tmAscent, 0, NULL, 0, 0, FALSE);
			ScriptStringFree(&t_analysis);
		}
		SelectObject(t_windows.dc, t_old);
	}

	// By the layout: each glyph at its place
	Picture t_layout(t_width, t_height);
	SetTextAlign(t_layout.dc, TA_LEFT | TA_BASELINE);
	for (const Span& t_span : p_spans)
	{
		Font t_font(t_span.font.lfFaceName, kLayoutSize);
		HGDIOBJ t_old = SelectObject(t_layout.dc, t_font.handle);
		for (const MCTextLayoutGlyph& t_glyph : t_span.glyphs)
		{
			WORD t_index = WORD(t_glyph.index);
			int t_x = int(floor(t_glyph.x * kLayoutSize / kSize + 0.5));
			int t_y = int(floor(t_glyph.y * kLayoutSize / kSize + 0.5));
			ExtTextOutW(t_layout.dc, t_margin + t_x, t_baseline + t_y, ETO_GLYPH_INDEX, NULL,
						(LPCWSTR)&t_index, 1, NULL);
		}
		SelectObject(t_layout.dc, t_old);
	}
	GdiFlush();

	Dots t_dots = {0, 0};
	for (size_t i = 0; i < size_t(t_width) * t_height; i++)
	{
		if (t_windows.IsBlack(i))
			t_dots.all++;
		if (t_windows.IsBlack(i) != t_layout.IsBlack(i))
			t_dots.unlike++;
	}
	return t_dots;
}

////////////////////////////////////////////////////////////////////////////////

class TextLayoutOnWindows : public ::testing::Test
{
protected:
	void SetUp() override { ASSERT_TRUE(MCTextLayoutInitialize()); }
	void TearDown() override { MCTextLayoutFinalize(); }
};

std::string In(const wchar_t *p_font)
{
	std::string t_in(" in ");
	for (; *p_font != 0; p_font++)
		t_in += char(*p_font);
	return t_in;
}

}

////////////////////////////////////////////////////////////////////////////////

TEST_F(TextLayoutOnWindows, EveryTextCanBePrinted)
{
	for (const wchar_t *t_name : kFonts)
	{
		Font t_font(t_name, kSize);
		for (const Text& t_text : AllTexts())
		{
			SCOPED_TRACE(t_text.name + In(t_name));
			size_t t_count = 0;
			for (const Span& t_span : LayoutOf(t_text.text, t_font))
			{
				EXPECT_EQ(WrongWithClusters(t_span), "");
				t_count += t_span.chars.size();
			}
			EXPECT_EQ(t_count, wcslen(t_text.text));
		}
	}
}

TEST_F(TextLayoutOnWindows, EachGlyphStandsWhereWindowsPutsIt)
{
	for (const Text& t_text : kTexts)
	{
		int t_fonts = 0;
		for (const wchar_t *t_name : kFonts)
		{
			SCOPED_TRACE(t_text.name + In(t_name));
			Font t_font(t_name, kSize);
			if (!t_font.Has(t_name, t_text.text))
				continue;
			t_fonts++;
			Dots t_dots = Compare(t_text.text, t_name, LayoutOf(t_text.text, t_font));
			EXPECT_GT(t_dots.all, 0);
			EXPECT_EQ(t_dots.unlike, 0) << "of " << t_dots.all << " dots";
		}
		EXPECT_GT(t_fonts, 0) << t_text.name << ": no font has it";
	}
}

// What a font has not comes from others, and is no other text for that: Windows
// draws the pieces of a text in an order of its own.
TEST_F(TextLayoutOnWindows, LettersOfOtherFontsAreInTheirPlaces)
{
	EXPECT_EQ(AsSeen(LayoutOf(L"\u05e9\u05dc\u05d5\u05dd 123 \u05d0\u05d1", Font(L"Segoe UI", kSize))),
			  L"\u05d1\u05d0 123 \u05dd\u05d5\u05dc\u05e9");

	int t_fonts = 0;
	for (const wchar_t *t_name : kFonts)
	{
		Font t_font(t_name, kSize);
		bool t_without_hebrew = t_font.Has(t_name, L"a") && !t_font.Has(t_name, L"\u05d0");
		if (t_without_hebrew)
			t_fonts++;
		for (const Text& t_text : AllTexts())
		{
			SCOPED_TRACE(t_text.name + In(t_name));
			if (!HasRightToLeft(t_text.text))
			{
				EXPECT_EQ(AsSeen(LayoutOf(t_text.text, t_font)), t_text.text);
			}
			else if (t_without_hebrew)
			{
				EXPECT_EQ(AsSeen(LayoutOf(t_text.text, t_font)), AsSeen(LayoutOf(t_text.text, Font(L"Segoe UI", kSize))));
			}
		}
	}
	EXPECT_GT(t_fonts, 0) << "every font has Hebrew letters";
}

////////////////////////////////////////////////////////////////////////////////

#endif
