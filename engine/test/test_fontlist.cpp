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
#include "objdefs.h"
#include "parsedef.h"

#include "flst.h"
#include "graphics.h"
#include "graphics_util.h"
#include "systemfonts.h"

#include <string>
#include <vector>

////////////////////////////////////////////////////////////////////////////////

// The list of the fonts that were asked for (flst.h), on a system that only counts what it
// makes. What the systems make is for the script tests, such as core/interface/font-faces.

namespace
{

struct Counts
{
	std::vector<std::string> made;
	int unmade = 0;
	int gone = 0;
};

class CountingFonts: public MCSystemFonts
{
public:
	CountingFonts(Counts& x_counts, NoSize p_nosize, bool p_printer_fonts)
		: m_counts(x_counts), m_nosize(p_nosize), m_printer_fonts(p_printer_fonts)
	{
	}

	~CountingFonts(void) override
	{
		m_counts . gone++;
	}

	void make(MCNameRef p_name, uint2 p_size, uint2 p_style, bool p_printer, MCFontStruct& r_font) override
	{
		MCAutoStringRefAsUTF8String t_name;
		ASSERT_TRUE(t_name . Lock(MCNameGetString(p_name)));
		m_counts . made . push_back(std::string(*t_name) + " " + std::to_string(p_size) + " " + std::to_string(p_style) + (p_printer ? " printer" : ""));
		r_font . fid = (MCSysFontHandle)(uintptr_t)m_counts . made . size();
		r_font . typeface = r_font . fid;
		r_font . m_ascent = p_size;
	}

	void unmake(MCFontStruct& p_font) override
	{
		EXPECT_LT((uintptr_t)p_font . fid, 1000u) << "the system's own";
		m_counts . unmade++;
	}

	bool hasprinterfonts(void) const override { return m_printer_fonts; }
	NoSize nosize(void) const override { return m_nosize; }

	// (handles of 1000 and more are the system's)
	bool adopt(MCSysFontHandle p_handle, MCNameRef p_name, MCNewAutoNameRef& r_name, uint2& r_size, uint2& r_style, MCFontStruct& r_font) override
	{
		if ((uintptr_t)p_handle < 1000)
			return false;
		r_name = p_name != nil ? p_name : MCNAME("Its own name");
		r_size = 13;
		r_style = 7;
		r_font . fid = p_handle;
		r_font . typeface = p_handle;
		return true;
	}

	bool listnames(MCStringRef p_type, MCListRef& r_names) override { return false; }
	bool listsizes(MCStringRef p_name, MCListRef& r_sizes) override { return MCFontListAnySize(r_sizes); }
	bool liststyles(MCStringRef p_name, uint2 p_size, MCListRef& r_styles) override { return false; }
	bool listfaces(MCStringRef p_name, MCListRef& r_faces) override { return false; }

private:
	Counts& m_counts;
	NoSize m_nosize;
	bool m_printer_fonts;
};

std::string text(MCStringRef p_string)
{
	MCAutoStringRefAsUTF8String t_text;
	return t_text . Lock(p_string) ? *t_text : "?";
}

std::string text(MCNameRef p_name)
{
	return text(MCNameGetString(p_name));
}

} // namespace

class fontlist: public ::testing::Test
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

	Counts m_counts;
};

TEST_F(fontlist, each_font_is_made_once)
{
	{
		MCFontlist t_list(new CountingFonts(m_counts, MCSystemFonts::kNoSizeIsASize, false));

		MCFontStruct *t_arial = t_list . getfont(MCNAME("Arial"), 12, 0, False);
		ASSERT_TRUE(t_arial != nullptr);
		EXPECT_EQ(t_arial -> size, 12);
		EXPECT_EQ(t_arial -> m_ascent, 12);
		EXPECT_EQ(t_list . getfont(MCNAME("Arial"), 12, 0, False), t_arial);
		EXPECT_EQ(t_list . getfont(MCNAME("ARIAL"), 12, 0, False), t_arial);

		EXPECT_NE(t_list . getfont(MCNAME("Arial"), 13, 0, False), t_arial);
		EXPECT_NE(t_list . getfont(MCNAME("Arial"), 12, 1, False), t_arial);
		EXPECT_NE(t_list . getfont(MCNAME("Arial,Unicode"), 12, 0, False), t_arial);
		EXPECT_EQ(m_counts . made, (std::vector<std::string>{"Arial 12 0", "Arial 13 0", "Arial 12 1", "Arial,Unicode 12 0"}));
		EXPECT_EQ(m_counts . unmade, 0);
	}
	EXPECT_EQ(m_counts . unmade, 4);
	EXPECT_EQ(m_counts . gone, 1);
}

// Only Windows has other fonts for paper
TEST_F(fontlist, fonts_for_paper_are_others_where_there_are_any)
{
	{
		MCFontlist t_list(new CountingFonts(m_counts, MCSystemFonts::kNoSizeIsASize, true));
		MCFontStruct *t_screen = t_list . getfont(MCNAME("Arial"), 12, 0, False);
		MCFontStruct *t_paper = t_list . getfont(MCNAME("Arial"), 12, 0, True);
		EXPECT_NE(t_screen, t_paper);
		EXPECT_FALSE(t_screen -> printer);
		EXPECT_TRUE(t_paper -> printer);
		EXPECT_FALSE(MCFontStructToMCGFont(t_screen) . ideal);
		EXPECT_TRUE(MCFontStructToMCGFont(t_paper) . ideal);
		EXPECT_EQ(t_list . getfont(MCNAME("Arial"), 12, 0, True), t_paper);
	}
	EXPECT_EQ(m_counts . made, (std::vector<std::string>{"Arial 12 0", "Arial 12 0 printer"}));

	m_counts . made . clear();
	MCFontlist t_list(new CountingFonts(m_counts, MCSystemFonts::kNoSizeIsASize, false));
	MCFontStruct *t_screen = t_list . getfont(MCNAME("Arial"), 12, 0, False);
	EXPECT_EQ(t_list . getfont(MCNAME("Arial"), 12, 0, True), t_screen);
	EXPECT_FALSE(t_screen -> printer);
	EXPECT_EQ(m_counts . made . size(), 1u);
}

TEST_F(fontlist, a_font_of_no_size)
{
	struct { MCSystemFonts::NoSize nosize; int same_style, other_style; } k_cases[] =
	{
		// Which of the three below it is, or 3 for one more
		{ MCSystemFonts::kNoSizeIsAnyOfTheName, 0, 0 },
		{ MCSystemFonts::kNoSizeIsAnyOfTheStyle, 1, 3 },
		{ MCSystemFonts::kNoSizeIsASize, 3, 3 },
	};
	for (const auto& t_case : k_cases)
	{
		SCOPED_TRACE(t_case . nosize);
		MCFontlist t_list(new CountingFonts(m_counts, t_case . nosize, false));
		std::vector<MCFontStruct *> t_fonts;
		t_fonts . push_back(t_list . getfont(MCNAME("Arial"), 12, 1, False));
		t_fonts . push_back(t_list . getfont(MCNAME("Arial"), 14, 2, False));
		t_fonts . push_back(t_list . getfont(MCNAME("Times"), 14, 3, False));

		auto t_which = [&](MCFontStruct *p_font) {
			size_t i = 0;
			while (i < t_fonts . size() && t_fonts[i] != p_font)
				i++;
			return (int)i;
		};
		EXPECT_EQ(t_which(t_list . getfont(MCNAME("Arial"), 0, 2, False)), t_case . same_style);
		EXPECT_EQ(t_which(t_list . getfont(MCNAME("Arial"), 0, 4, False)), t_case . other_style);
		// None has that name yet, so it is made, and then it is there
		MCFontStruct *t_courier = t_list . getfont(MCNAME("Courier"), 0, 0, False);
		EXPECT_EQ(t_which(t_courier), 3);
		EXPECT_EQ(t_list . getfont(MCNAME("Courier"), 0, 0, False), t_courier);
	}
}

TEST_F(fontlist, a_font_says_what_it_was_asked_for_with)
{
	MCFontlist t_list(new CountingFonts(m_counts, MCSystemFonts::kNoSizeIsASize, true));
	MCNameRef t_name = nil;
	uint2 t_size = 0, t_style = 0;
	Boolean t_printer = False;

	// Of an empty list, and of one that has others (it was asked for ever on Windows, and
	// crashed the others)
	MCFontStruct t_stranger;
	EXPECT_FALSE(t_list . getfontstructinfo(t_name, t_size, t_style, t_printer, &t_stranger));
	t_list . getfont(MCNAME("Arial"), 12, 0, False);
	EXPECT_FALSE(t_list . getfontstructinfo(t_name, t_size, t_style, t_printer, &t_stranger));
	EXPECT_FALSE(t_list . getfontstructinfo(t_name, t_size, t_style, t_printer, nil));

	MCFontStruct *t_font = t_list . getfont(MCNAME("Times"), 14, 3, True);
	ASSERT_TRUE(t_list . getfontstructinfo(t_name, t_size, t_style, t_printer, t_font));
	EXPECT_EQ(text(t_name), "Times");
	EXPECT_EQ(t_size, 14);
	EXPECT_EQ(t_style, 3);
	EXPECT_TRUE(t_printer);
}

// Those that the Mac gives for what it draws itself
TEST_F(fontlist, a_font_of_the_systems_own)
{
	{
		MCFontlist t_list(new CountingFonts(m_counts, MCSystemFonts::kNoSizeIsAnyOfTheName, false));
		MCFontStruct *t_font = t_list . getfontbyhandle((MCSysFontHandle)2000, nil);
		ASSERT_TRUE(t_font != nullptr);
		EXPECT_EQ(t_list . getfontbyhandle((MCSysFontHandle)2000, MCNAME("Another name")), t_font);

		MCNameRef t_name = nil;
		uint2 t_size = 0, t_style = 0;
		Boolean t_printer = True;
		ASSERT_TRUE(t_list . getfontstructinfo(t_name, t_size, t_style, t_printer, t_font));
		EXPECT_EQ(text(t_name), "Its own name");
		EXPECT_EQ(t_size, 13);
		EXPECT_EQ(t_style, 7);
		EXPECT_FALSE(t_printer);

		// Its name does not find it, with its size and style neither
		EXPECT_NE(t_list . getfont(MCNAME("Its own name"), 13, 7, False), t_font);
		EXPECT_NE(t_list . getfont(MCNAME("Its own name"), 0, 7, False), t_font);

		MCFontStruct *t_named = t_list . getfontbyhandle((MCSysFontHandle)2001, MCNAME("(Menu)"));
		ASSERT_TRUE(t_list . getfontstructinfo(t_name, t_size, t_style, t_printer, t_named));
		EXPECT_EQ(text(t_name), "(Menu)");

		// A handle of a font that was made is that font, and any other is none
		EXPECT_EQ(t_list . getfontbyhandle((MCSysFontHandle)1, nil), t_list . getfont(MCNAME("Its own name"), 13, 7, False));
		EXPECT_EQ(t_list . getfontbyhandle((MCSysFontHandle)500, nil), nullptr);
	}
	EXPECT_EQ(m_counts . unmade, 1);
}

TEST_F(fontlist, a_system_without_fonts)
{
	MCFontlist t_list(nullptr);
	EXPECT_EQ(t_list . getfont(MCNAME("Arial"), 12, 0, False), nullptr);
	EXPECT_EQ(t_list . getfontbyhandle((MCSysFontHandle)2000, nil), nullptr);

	MCAutoListRef t_names;
	EXPECT_FALSE(t_list . getfontnames(kMCEmptyString, &t_names));
	EXPECT_FALSE(t_list . getfontsizes(kMCEmptyString, &t_names));
	EXPECT_FALSE(t_list . getfontstyles(kMCEmptyString, 12, &t_names));
	EXPECT_FALSE(t_list . getfontfaces(kMCEmptyString, &t_names));

	EXPECT_EQ(MCFontStructToMCGFont(nil) . fid, nullptr);
	EXPECT_EQ(MCFontStructToMCGFont(nil) . size, 0);
}

////////////////////////////////////////////////////////////////////////////////

// Stacks from before 7.0 have fonts such as "Arial,Unicode". With Android and in a web page
// the last letter of the name was lost with the comma
TEST_F(fontlist, the_name_ends_before_a_comma)
{
	struct { const char *asked, *name; } k_names[] =
	{
		{ "Arial", "Arial" },
		{ "Arial,Unicode", "Arial" },
		{ "MS Gothic,Japanese", "MS Gothic" },
		{ "A,B,C", "A" },
		{ "Arial,", "Arial" },
		{ ",Unicode", "" },
		{ "", "" },
	};
	for (const auto& t_case : k_names)
	{
		MCNewAutoNameRef t_asked;
		ASSERT_TRUE(MCNameCreateWithNativeChars((const char_t *)t_case . asked, strlen(t_case . asked), &t_asked));
		MCAutoStringRef t_name;
		ASSERT_TRUE(MCFontNameWithoutEncoding(*t_asked, &t_name));
		EXPECT_EQ(text(*t_name), t_case . name) << t_case . asked;
	}
}

// In a web page the fontSizes were an error
TEST_F(fontlist, any_size_is_a_zero)
{
	MCAutoListRef t_sizes;
	ASSERT_TRUE(MCFontListAnySize(&t_sizes));
	MCAutoStringRef t_text;
	ASSERT_TRUE(MCListCopyAsString(*t_sizes, &t_text));
	EXPECT_EQ(text(*t_text), "0");
}
