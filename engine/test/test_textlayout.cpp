/* Copyright (C) 2026 OpenXTalk-Beyond contributors

This file is part of OpenXTalk-Beyond, a fork of LiveCode Community.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

#include "gtest/gtest.h"

#include "prefix.h"

#include "globdefs.h"
#include "globals.h"

#include "textlayout.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <string>
#include <vector>

#if defined(_WINDOWS_DESKTOP)
#include <usp10.h>
#elif defined(_MAC_DESKTOP)
#include <CoreText/CoreText.h>
#elif defined(_LINUX_DESKTOP)
#include "lnxflst.h"
#endif

////////////////////////////////////////////////////////////////////////////////

// The layout of a text for a PDF (textlayout.h): which glyphs of which fonts
// stand for its characters, and where they go. cairo writes the PDF, with the
// text beside the glyphs, and one text whose clusters it does not take leaves
// nothing at all of the document.

namespace
{

typedef std::vector<uint16_t> Clusters;

// What cairo asks of clusters: every glyph belongs to one, and they come in the
// order of the glyphs, from the first to the last or the other way
bool clusters_fit(const Clusters& p_clusters, uint32_t p_glyph_count)
{
	bool t_up, t_down;
	t_up = t_down = true;
	for(size_t i = 0; i < p_clusters . size(); i++)
	{
		if (p_clusters[i] > p_glyph_count)
			return false;
		if (i > 0 && p_clusters[i] < p_clusters[i - 1])
			t_up = false;
		if (i > 0 && p_clusters[i] > p_clusters[i - 1])
			t_down = false;
	}
	return (t_up && p_clusters . front() == 0) || (t_down && p_clusters . back() == 0);
}

Clusters sorted(Clusters p_clusters)
{
	MCTextLayoutSortClusters(p_clusters . empty() ? nullptr : &p_clusters[0], (uint32_t)p_clusters . size());
	return p_clusters;
}

} // namespace

TEST(textlayout, sort_clusters_leaves_those_that_fit)
{
	EXPECT_EQ(sorted(Clusters()), Clusters());
	EXPECT_EQ(sorted(Clusters({0})), Clusters({0}));
	EXPECT_EQ(sorted(Clusters({0, 1, 2, 3})), Clusters({0, 1, 2, 3}));
	EXPECT_EQ(sorted(Clusters({0, 0, 2, 5, 5})), Clusters({0, 0, 2, 5, 5}));
	EXPECT_EQ(sorted(Clusters({3, 2, 1, 0})), Clusters({3, 2, 1, 0}));
	EXPECT_EQ(sorted(Clusters({5, 5, 2, 0, 0})), Clusters({5, 5, 2, 0, 0}));
	EXPECT_EQ(sorted(Clusters({1, 0})), Clusters({1, 0}));
}

TEST(textlayout, sort_clusters_that_go_back_and_forth)
{
	// The second character's glyph in front of the first one's, at the start of
	// a text, inside it and at its end
	EXPECT_EQ(sorted(Clusters({1, 0, 2, 3})), Clusters({0, 0, 2, 3}));
	EXPECT_EQ(sorted(Clusters({0, 2, 1, 3})), Clusters({0, 1, 1, 3}));
	EXPECT_EQ(sorted(Clusters({0, 1, 3, 2})), Clusters({0, 1, 2, 2}));
	EXPECT_EQ(sorted(Clusters({0, 4, 3, 1, 5})), Clusters({0, 1, 1, 1, 5}));
	// (right to left)
	EXPECT_EQ(sorted(Clusters({3, 1, 2, 0})), Clusters({3, 1, 1, 0}));
	EXPECT_EQ(sorted(Clusters({2, 3, 1, 0})), Clusters({2, 2, 1, 0}));
}

TEST(textlayout, sort_clusters_that_leave_glyphs_out)
{
	// The first character has two glyphs, and the second one is given
	EXPECT_EQ(sorted(Clusters({1, 2, 3})), Clusters({0, 2, 3}));
	EXPECT_EQ(sorted(Clusters({1, 1, 2})), Clusters({0, 0, 2}));
	EXPECT_EQ(sorted(Clusters({4, 2, 1, 1})), Clusters({4, 2, 0, 0}));
	EXPECT_EQ(sorted(Clusters({7})), Clusters({0}));
}

TEST(textlayout, sorted_clusters_always_fit)
{
	// Every way to give four characters one of four glyphs
	for(int i = 0; i < 4 * 4 * 4 * 4; i++)
	{
		Clusters t_clusters({ (uint16_t)(i & 3), (uint16_t)((i >> 2) & 3), (uint16_t)((i >> 4) & 3), (uint16_t)(i >> 6) });
		EXPECT_TRUE(clusters_fit(sorted(t_clusters), 4)) << i;
		if (clusters_fit(t_clusters, 4))
		{
			EXPECT_EQ(sorted(t_clusters), t_clusters) << i;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////

// (The engine of a server prints nothing, and lays out no text)
#if !defined(MODE_SERVER)

#if defined(_WINDOWS_DESKTOP) || defined(_MAC_DESKTOP) || defined(_LINUX_DESKTOP)

namespace
{

typedef std::vector<unichar_t> Characters;

// Which of the fonts below have all characters of a text
enum Fonts
{
	kEveryFont,		// but the last three, that is
	kSomeFonts,
	kNoFont,
};

struct Text
{
	const char *name;
	// Its characters, in hex
	const char *characters;
	Fonts fonts;
};

const Text k_texts[] =
{
	{ "Arabic", "645 631 62D 628 627 20 628 627 644 639 627 644 645 20 31 32 33 20 644 627 20 645 631 62D 628 627", kEveryFont },
	{ "Arabic with a space at each end", "20 644 627 20 645 631 62D 628 627 20 628 627 644 639 627 644 645 20", kEveryFont },
	{ "Arabic with marks", "645 64F 62D 64E 645 651 64E 62F 20 645 64F", kEveryFont },
	{ "Persian", "645 6CC 200C 62E 648 627 647 645 20 62E 627 646 647 200C 647 627", kEveryFont },
	{ "Hebrew", "5E9 5DC 5D5 5DD 20 5E2 5D5 5DC 5DD 20 31 32 33 20 5D0 5D1 5D2 20 5E9 5DC 5D5 5DD", kEveryFont },
	{ "Hebrew with a space at each end", "20 5D0 5D1 5D2 20 5E9 5DC 5D5 5DD 20", kEveryFont },
	{ "Hebrew with points", "5E9 5C1 5B8 5DC 5D5 5B9 5DD 20 5E9 5DC 5D5 5DD", kEveryFont },
	{ "Hebrew with a point at the end", "5DC 5E9 5C1 5B8", kEveryFont },
	{ "Hebrew with brackets", "5D0 5D1 20 28 5D2 5D3 29 20 5D4 2E", kEveryFont },
	{ "Hebrew and Arabic", "5D0 5D1 645 631 5D2", kEveryFont },
	{ "Latin, Hebrew and Arabic", "41 62 20 5D0 5D1 20 64 65 20 645 631 20 31 32 20 67", kEveryFont },
	{ "Latin with accents", "E9 E8 20 159 17E 20 65 301 20 61 308 20 78", kEveryFont },
	{ "Latin with marks of their own", "78 302 20 71 303 20 6D 304 20 7A 331 20 78", kSomeFonts },
	{ "Greek", "20 3B1 3B2 3AD 20 3B3 20", kEveryFont },
	{ "Hindi", "20 928 92E 938 94D 924 947 20 926 941 928 93F 92F 93E 20 915 94D 937 93F 20", kSomeFonts },
	{ "Hindi with a vowel in front", "915 93F 924 93F", kSomeFonts },
	{ "Thai", "20 E2A E27 E31 E2A E14 E35 20 E19 E49 E33 20", kSomeFonts },
	{ "Chinese, Japanese and Korean", "20 4F60 597D FF0C 4E16 20 3053 3093 20 D55C AE00 20", kSomeFonts },
	{ "emoji", "61 1F600 62 20 1F44D 1F3FD 20 1F1EC 1F1E7 20 2764 FE0F", kSomeFonts },
	{ "five scripts", "3B1 20 928 92E 20 3B2 20 E2A 20 5D0 20 3B3", kSomeFonts },
	{ "a bullet", "2022", kEveryFont },
	{ "a bullet and a NUL", "2022 0", kEveryFont },
	{ "a NUL inside", "41 0 42", kEveryFont },
	{ "a NUL alone", "0", kEveryFont },
	{ "control characters", "41 1 2 7 1F 42", kNoFont },
	{ "noncharacters", "41 FFFF 42 FFFE", kNoFont },
	{ "half a surrogate pair", "41 D83D 42", kNoFont },
	{ "characters of no width", "41 200B 42 20 3B1 200B 3B2 200D 3B3", kEveryFont },
	{ "as many items as there is room for at first", "61 5D0 61 5D0 61 5D0 61 5D0 61 5D0 61 5D0 61 5D0 61 5D0 61 5D0 61 5D0 61 5D0 61 5D0 61 5D0 61 5D0 61 5D0 61 5D0", kEveryFont },
};

Characters text_characters(const Text& p_text)
{
	Characters t_characters;
	const char *t_next;
	t_next = p_text . characters;
	while(*t_next != '\0')
	{
		char *t_end;
		unsigned long t_codepoint;
		t_codepoint = strtoul(t_next, &t_end, 16);
		if (t_codepoint > 0xffff)
		{
			t_characters . push_back((unichar_t)(0xD800 + ((t_codepoint - 0x10000) >> 10)));
			t_characters . push_back((unichar_t)(0xDC00 + ((t_codepoint - 0x10000) & 0x3ff)));
		}
		else
			t_characters . push_back((unichar_t)t_codepoint);
		t_next = t_end;
		while(*t_next == ' ')
			t_next++;
	}
	return t_characters;
}

#if defined(_WINDOWS_DESKTOP)
// A letter of Hebrew or Arabic, or a mark of one
bool is_right_to_left(unichar_t p_character)
{
	return p_character >= 0x0590 && p_character < 0x0800;
}
#endif

// What a layout gave
struct Layout
{
	std::vector<Characters> pieces;
	bool fits;
	bool fits_once_sorted;
	std::string spans;
#if defined(_WINDOWS_DESKTOP)
	// What is seen of it, from left to right
	Characters seen;
	// The font that was asked for, and whether another one had to help out
	std::string font;
	bool other_font;
	HDC dc;
	int left, baseline;
#endif
};

bool collect_span(void *p_context, const MCTextLayoutSpan *p_span)
{
	Layout *t_layout;
	t_layout = static_cast<Layout *>(p_context);

	Clusters t_clusters(p_span -> clusters, p_span -> clusters + p_span -> char_count);
	bool t_fits;
	t_fits = clusters_fit(t_clusters, p_span -> glyph_count);
	if (!t_fits)
		t_layout -> fits = false;
	if (!clusters_fit(sorted(t_clusters), p_span -> glyph_count))
		t_layout -> fits_once_sorted = false;

	t_layout -> pieces . push_back(Characters(p_span -> chars, p_span -> chars + p_span -> char_count));

	char t_line[64];
	snprintf(t_line, sizeof(t_line), "\n  %u characters, %u glyphs, clusters", (unsigned)p_span -> char_count, (unsigned)p_span -> glyph_count);
	t_layout -> spans += t_line;
	for(size_t i = 0; i < t_clusters . size(); i++)
		t_layout -> spans += " " + std::to_string(t_clusters[i]);

#if defined(_WINDOWS_DESKTOP)
	// The clusters go down where the letters go from right to left. Where there
	// is only one, the letters say it
	Characters t_seen(t_layout -> pieces . back());
	if (!t_seen . empty() && (t_clusters . front() > t_clusters . back() ||
		(t_clusters . front() == t_clusters . back() && is_right_to_left(t_seen[0]))))
		std::reverse(t_seen . begin(), t_seen . end());
	t_layout -> seen . insert(t_layout -> seen . end(), t_seen . begin(), t_seen . end());

	LOGFONTA t_font;
	if (GetObjectA((HFONT)p_span -> font, sizeof(t_font), &t_font))
	{
		t_layout -> spans += std::string(", ") + t_font . lfFaceName;
		if (t_layout -> font != t_font . lfFaceName)
			t_layout -> other_font = true;
	}

	SelectObject(t_layout -> dc, (HFONT)p_span -> font);
	for(uint32_t i = 0; i < p_span -> glyph_count; i++)
	{
		WCHAR t_glyph;
		t_glyph = (WCHAR)p_span -> glyphs[i] . index;
		ExtTextOutW(t_layout -> dc, t_layout -> left + (int)p_span -> glyphs[i] . x, t_layout -> baseline + (int)p_span -> glyphs[i] . y, ETO_GLYPH_INDEX, nullptr, &t_glyph, 1, nullptr);
	}
#endif

	return true;
}

} // namespace

#endif

////////////////////////////////////////////////////////////////////////////////

#if defined(_WINDOWS_DESKTOP)

namespace
{

// Whether the pieces are the text and nothing else. They come in the order in
// which they are drawn: where some of it goes from right to left that is not
// the order of the text.
bool make_up_the_text(std::vector<Characters> p_pieces, const Characters& p_text)
{
	// The long ones first: one letter can be found inside of them too
	std::stable_sort(p_pieces . begin(), p_pieces . end(), [](const Characters& a, const Characters& b) { return a . size() > b . size(); });

	std::vector<bool> t_found(p_text . size(), false);
	for(const Characters& t_piece : p_pieces)
	{
		size_t t_start;
		t_start = 0;
		while(t_start + t_piece . size() <= p_text . size() &&
				!(std::equal(t_piece . begin(), t_piece . end(), p_text . begin() + t_start) &&
				  std::count(t_found . begin() + t_start, t_found . begin() + t_start + t_piece . size(), true) == 0))
			t_start++;
		if (t_start + t_piece . size() > p_text . size())
			return false;
		std::fill(t_found . begin() + t_start, t_found . begin() + t_start + t_piece . size(), true);
	}
	return std::count(t_found . begin(), t_found . end(), false) == 0;
}

// The size of the layout's own fonts
const int k_size = 256;
const int k_left = 300;
const int k_baseline = 420;
const int k_height = 720;

// A picture of black text on white
class Picture
{
public:
	Picture(int p_width)
		: m_width(p_width), m_stride((p_width + 31) / 32 * 4), m_bits(nullptr)
	{
		struct
		{
			BITMAPINFOHEADER header;
			RGBQUAD colors[2];
		} t_info;
		memset(&t_info, 0, sizeof(t_info));
		t_info . header . biSize = sizeof(t_info . header);
		t_info . header . biWidth = m_width;
		t_info . header . biHeight = -k_height;
		t_info . header . biPlanes = 1;
		t_info . header . biBitCount = 1;
		t_info . colors[1] . rgbRed = t_info . colors[1] . rgbGreen = t_info . colors[1] . rgbBlue = 255;

		dc = CreateCompatibleDC(nullptr);
		m_bitmap = CreateDIBSection(dc, (BITMAPINFO *)&t_info, DIB_RGB_COLORS, (void **)&m_bits, nullptr, 0);
		m_old_bitmap = SelectObject(dc, m_bitmap);
		PatBlt(dc, 0, 0, m_width, k_height, WHITENESS);
		SetBkMode(dc, TRANSPARENT);
		SetTextAlign(dc, TA_BASELINE);
	}

	~Picture()
	{
		SelectObject(dc, GetStockObject(SYSTEM_FONT));
		SelectObject(dc, m_old_bitmap);
		DeleteDC(dc);
		DeleteObject(m_bitmap);
	}

	bool ink(int x, int y) const
	{
		return ((m_bits[y * m_stride + x / 8] >> (7 - x % 8)) & 1) == 0;
	}

	// The part that has ink: empty when there is none
	RECT bounds() const
	{
		RECT t_bounds = { m_width, k_height, 0, 0 };
		for(int y = 0; y < k_height; y++)
			for(int x = 0; x < m_width; x++)
				if (ink(x, y))
				{
					if (x < t_bounds . left) t_bounds . left = x;
					if (y < t_bounds . top) t_bounds . top = y;
					if (x >= t_bounds . right) t_bounds . right = x + 1;
					if (y >= t_bounds . bottom) t_bounds . bottom = y + 1;
				}
		if (t_bounds . right == 0)
			t_bounds . left = t_bounds . top = 0;
		return t_bounds;
	}

	HDC dc;

private:
	Picture(const Picture&);
	Picture& operator=(const Picture&);

	int m_width, m_stride;
	unsigned char *m_bits;
	HBITMAP m_bitmap;
	HGDIOBJ m_old_bitmap;
};

std::string describe(const Characters& p_characters)
{
	std::string t_text;
	for(unichar_t t_character : p_characters)
	{
		char t_number[8];
		snprintf(t_number, sizeof(t_number), " %X", (unsigned)t_character);
		t_text += t_number;
	}
	return t_text;
}

std::string describe(const RECT& p_rect)
{
	char t_text[64];
	snprintf(t_text, sizeof(t_text), "%ld,%ld,%ld,%ld", (long)p_rect . left, (long)p_rect . top, (long)p_rect . right, (long)p_rect . bottom);
	return t_text;
}

// Empty when both have the same ink at the same place
std::string difference(const Picture& p_expected, const Picture& p_actual)
{
	RECT t_expected, t_actual;
	t_expected = p_expected . bounds();
	t_actual = p_actual . bounds();
	if (!EqualRect(&t_expected, &t_actual))
		return "the text is at " + describe(t_actual) + " and Windows has it at " + describe(t_expected);

	int t_count;
	t_count = 0;
	for(int y = t_expected . top; y < t_expected . bottom; y++)
		for(int x = t_expected . left; x < t_expected . right; x++)
			if (p_expected . ink(x, y) != p_actual . ink(x, y))
				t_count++;
	return t_count == 0 ? "" : std::to_string(t_count) + " pixels are not as Windows draws them";
}

} // namespace

TEST(textlayout, lays_out_what_windows_draws)
{
	// Fonts of every Windows. The last three have no letters of Arabic, Hebrew,
	// Hindi, Thai, Chinese or Korean: these come from the fonts that Windows
	// takes then
	const char *k_fonts[] = { "Segoe UI", "Arial", "Times New Roman", "Tahoma", "Microsoft Sans Serif", "Courier New", "Verdana", "Trebuchet MS", "Georgia" };

	ASSERT_TRUE(MCTextLayoutInitialize());

	// What is seen of each text in the first of the fonts
	std::vector<std::string> t_seen_at_first;

	for(const char *t_name : k_fonts)
	{
		bool t_has_every_script;
		t_has_every_script = strcmp(t_name, "Verdana") != 0 && strcmp(t_name, "Trebuchet MS") != 0 && strcmp(t_name, "Georgia") != 0;

		LOGFONTA t_info;
		memset(&t_info, 0, sizeof(t_info));
		t_info . lfHeight = -k_size;
		t_info . lfCharSet = DEFAULT_CHARSET;
		strcpy(t_info . lfFaceName, t_name);

		HFONT t_font;
		t_font = CreateFontIndirectA(&t_info);
		ASSERT_TRUE(t_font != nullptr);

		MCFontStruct t_font_struct;
		memset(&t_font_struct, 0, sizeof(t_font_struct));
		t_font_struct . fid = (MCSysFontHandle)t_font;
		t_font_struct . size = k_size;

		// Each text on its own, and as a piece of a line from right to left
		for(size_t i = 0; i < sizeof(k_texts) / sizeof(k_texts[0]) * 2; i++)
		{
			const Text& t_text = k_texts[i / 2];
			bool t_right_to_left;
			t_right_to_left = i % 2 != 0;
			SCOPED_TRACE(std::string(t_text . name) + ", " + t_name + (t_right_to_left ? ", right to left" : ""));

			Characters t_characters;
			t_characters = text_characters(t_text);

			// The screen shows nothing for a NUL, and the layout leaves it out
			Characters t_shown;
			for(unichar_t t_character : t_characters)
				if (t_character != 0)
					t_shown . push_back(t_character);

			int t_width;
			t_width = k_left * 2 + (int)t_characters . size() * k_size * 3 / 2;

			// Windows' own drawing of the text, with other fonts where this one
			// lacks a letter
			Picture t_expected(t_width);
			SelectObject(t_expected . dc, t_font);
			if (!t_shown . empty())
			{
				SCRIPT_STRING_ANALYSIS t_analysis;
				t_analysis = nullptr;
				ASSERT_EQ(ScriptStringAnalyse(t_expected . dc, &t_shown[0], (int)t_shown . size(), 0, -1, SSA_GLYPHS | SSA_FALLBACK | SSA_LINK | (t_right_to_left ? SSA_RTL : 0), 0, nullptr, nullptr, nullptr, nullptr, nullptr, &t_analysis), S_OK);
				EXPECT_EQ(ScriptStringOut(t_analysis, k_left, k_baseline, 0, nullptr, 0, 0, FALSE), S_OK);
				ScriptStringFree(&t_analysis);
			}

			Picture t_actual(t_width);
			Layout t_layout;
			t_layout . fits = t_layout . fits_once_sorted = true;
			t_layout . font = t_name;
			t_layout . other_font = false;
			t_layout . dc = t_actual . dc;
			t_layout . left = k_left;
			t_layout . baseline = k_baseline;
			EXPECT_TRUE(MCTextLayout(&t_characters[0], (uint32_t)t_characters . size(), &t_font_struct, t_right_to_left, collect_span, &t_layout));

			EXPECT_TRUE(t_layout . fits) << t_layout . spans;
			EXPECT_TRUE(make_up_the_text(t_layout . pieces, t_shown)) << t_layout . spans;

			// A letter that comes from another font is in the same place among
			// the others as if it did not. (Windows draws the pieces of a text
			// in an order of its own then.)
			if (t_seen_at_first . size() == i)
				t_seen_at_first . push_back(describe(t_layout . seen));
			EXPECT_EQ(describe(t_layout . seen), t_seen_at_first[i]) << t_layout . spans;
			if (!t_right_to_left && std::none_of(t_shown . begin(), t_shown . end(), is_right_to_left))
			{
				EXPECT_EQ(describe(t_layout . seen), describe(t_shown)) << t_layout . spans;
			}

			if (t_text . fonts == kEveryFont && t_has_every_script)
			{
				EXPECT_FALSE(t_layout . other_font) << t_layout . spans;
			}

			// Another font that has to help out is of the first one's size
			// here, and Windows takes it in the size that goes with the first
			// one. So only a text that is all in one font is the same picture.
			if (t_text . fonts != kNoFont && !t_layout . other_font)
			{
				EXPECT_EQ(difference(t_expected, t_actual), "") << t_layout . spans;
			}
		}

		DeleteObject(t_font);
	}

	MCTextLayoutFinalize();
}

#endif

////////////////////////////////////////////////////////////////////////////////

#if defined(_MAC_DESKTOP)

TEST(textlayout, clusters_of_every_script_fit)
{
	CTFontRef t_font;
	t_font = CTFontCreateWithName(CFSTR("Helvetica"), 24, nullptr);
	ASSERT_TRUE(t_font != nullptr);

	MCFontStruct t_font_struct;
	memset(&t_font_struct, 0, sizeof(t_font_struct));
	t_font_struct . fid = (MCSysFontHandle)t_font;

	ASSERT_TRUE(MCTextLayoutInitialize());

	for(const Text& t_text : k_texts)
	{
		SCOPED_TRACE(t_text . name);

		std::vector<unichar_t> t_characters;
		t_characters = text_characters(t_text);

		Layout t_layout;
		t_layout . fits = t_layout . fits_once_sorted = true;
		EXPECT_TRUE(MCTextLayout(&t_characters[0], (uint32_t)t_characters . size(), &t_font_struct, false, collect_span, &t_layout));
		EXPECT_TRUE(t_layout . fits_once_sorted) << t_layout . spans;
	}

	MCTextLayoutFinalize();
	CFRelease(t_font);
}

#endif

////////////////////////////////////////////////////////////////////////////////

#if defined(_LINUX_DESKTOP)

extern "C" int initialise_weak_link_glib();
extern "C" int initialise_weak_link_gobject();
extern void MCU_finalize_names();

TEST(textlayout, clusters_of_every_script_fit)
{
	ASSERT_TRUE(MCInitialize());
	ASSERT_TRUE(MCSInitialize());
	X_initialize_names();

	// (Pango is loaded with the list of fonts)
	ASSERT_TRUE(initialise_weak_link_glib() != 0 && initialise_weak_link_gobject() != 0);

	MCFontlist *t_fontlist;
	t_fontlist = MCFontlistCreateNew();
	uint2 t_size;
	t_size = 24;
	MCFontStruct *t_font;
	t_font = t_fontlist -> getfont(MCNAME("Sans"), t_size, 0, False);
	ASSERT_TRUE(t_font != nullptr);

	for(const Text& t_text : k_texts)
	{
		SCOPED_TRACE(t_text . name);

		Characters t_characters;
		t_characters = text_characters(t_text);

		Layout t_layout;
		t_layout . fits = t_layout . fits_once_sorted = true;
		EXPECT_TRUE(t_fontlist -> ctxt_layouttext(&t_characters[0], (uint32_t)t_characters . size(), t_font, collect_span, &t_layout));
		EXPECT_TRUE(t_layout . fits_once_sorted) << t_layout . spans;

		// The pieces are all of the text, in the order in which they are drawn.
		// A NUL ends it for Pango, which shows three characters for half of a
		// surrogate pair.
		Characters t_expected, t_actual;
		for(size_t i = 0; i < t_characters . size() && t_characters[i] != 0; i++)
			if (t_characters[i] < 0xD800 || t_characters[i] >= 0xE000)
				t_expected . push_back(t_characters[i]);
			else if (t_characters[i] < 0xDC00 && i + 1 < t_characters . size() && t_characters[i + 1] >= 0xDC00 && t_characters[i + 1] < 0xE000)
			{
				t_expected . push_back(t_characters[i]);
				t_expected . push_back(t_characters[++i]);
			}
			else
				t_expected . insert(t_expected . end(), 3, 0xFFFD);
		for(const Characters& t_piece : t_layout . pieces)
			t_actual . insert(t_actual . end(), t_piece . begin(), t_piece . end());
		std::sort(t_expected . begin(), t_expected . end());
		std::sort(t_actual . begin(), t_actual . end());
		EXPECT_EQ(t_actual, t_expected) << t_layout . spans;
	}

	t_fontlist -> destroy();
	MCU_finalize_names();
	MCSFinalize();
	MCFinalize();
}

#endif

#endif // !MODE_SERVER
