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

// (the engine of a server draws no controls)
#if defined(_LINUX_DESKTOP) && !defined(MODE_SERVER)

#include "lnx-appearance.h"
#include "lnx-theme-pictures.h"
#include "lnx-theme-widgets.h"

#include <gtk/gtk.h>

#include <string>

////////////////////////////////////////////////////////////////////////////////

// What GTK draws for a control (lnx-theme-widgets.h)

namespace
{

MCWidgetInfo Control(Widget_Type p_type, uint4 p_state = 0, uint4 p_attributes = 0, Widget_Part p_part = WTHEME_PART_UNDEFINED)
{
	MCWidgetInfo t_info;
	memset(&t_info, 0, sizeof(t_info));
	t_info . type = p_type;
	t_info . state = p_state;
	t_info . attributes = p_attributes;
	t_info . part = p_part;
	return t_info;
}

// The type and the flags, where the state is not of interest
std::string TypeAndFlags(const MCWidgetInfo& p_info)
{
	MCThemeGtkWidget t_widget;
	t_widget = MCThemeGtkGetWidget(p_info);
	return std::to_string(int(t_widget . type)) + ":" + std::to_string(t_widget . flags);
}

std::string TypeAndFlags(GtkThemeWidgetType p_type, gint p_flags = 0)
{
	return std::to_string(int(p_type)) + ":" + std::to_string(p_flags);
}

} // anonymous namespace

TEST(theme_widgets, the_state_of_a_button)
{
	MCThemeGtkWidget t_widget;
	t_widget = MCThemeGtkGetWidget(Control(WTHEME_TYPE_PUSHBUTTON));
	EXPECT_EQ(MOZ_GTK_BUTTON, t_widget . type);
	EXPECT_EQ(0, t_widget . flags);
	EXPECT_FALSE(t_widget . state . active || t_widget . state . focused || t_widget . state . inHover ||
				 t_widget . state . disabled || t_widget . state . isDefault || t_widget . state . canDefault);

	EXPECT_EQ(1, MCThemeGtkGetWidget(Control(WTHEME_TYPE_PUSHBUTTON, WTHEME_STATE_PRESSED)) . state . active);
	EXPECT_EQ(1, MCThemeGtkGetWidget(Control(WTHEME_TYPE_PUSHBUTTON, WTHEME_STATE_HASFOCUS)) . state . focused);
	EXPECT_EQ(1, MCThemeGtkGetWidget(Control(WTHEME_TYPE_PUSHBUTTON, WTHEME_STATE_HOVER)) . state . inHover);
	EXPECT_EQ(1, MCThemeGtkGetWidget(Control(WTHEME_TYPE_PUSHBUTTON, WTHEME_STATE_DISABLED)) . state . disabled);

	t_widget = MCThemeGtkGetWidget(Control(WTHEME_TYPE_PUSHBUTTON, WTHEME_STATE_HASDEFAULT | WTHEME_STATE_PRESSED | WTHEME_STATE_HOVER));
	EXPECT_EQ(1, t_widget . state . isDefault);
	EXPECT_EQ(1, t_widget . state . canDefault);
	EXPECT_EQ(1, t_widget . state . active);
	EXPECT_EQ(1, t_widget . state . inHover);
	EXPECT_EQ(0, t_widget . state . focused);
	EXPECT_EQ(0, t_widget . state . disabled);
}

TEST(theme_widgets, marks)
{
	EXPECT_EQ(TypeAndFlags(MOZ_GTK_CHECKBUTTON, 0), TypeAndFlags(Control(WTHEME_TYPE_CHECKBOX)));
	EXPECT_EQ(TypeAndFlags(MOZ_GTK_CHECKBUTTON, 1), TypeAndFlags(Control(WTHEME_TYPE_CHECKBOX, WTHEME_STATE_HILITED)));
	EXPECT_EQ(TypeAndFlags(MOZ_GTK_RADIOBUTTON, 0), TypeAndFlags(Control(WTHEME_TYPE_RADIOBUTTON, WTHEME_STATE_PRESSED)));
	EXPECT_EQ(TypeAndFlags(MOZ_GTK_RADIOBUTTON, 1), TypeAndFlags(Control(WTHEME_TYPE_RADIOBUTTON, WTHEME_STATE_HILITED | WTHEME_STATE_DISABLED)));
}

TEST(theme_widgets, tabs)
{
	EXPECT_EQ(TypeAndFlags(MOZ_GTK_TAB, MOZ_GTK_TAB_POS_TOP), TypeAndFlags(Control(WTHEME_TYPE_TAB)));
	EXPECT_EQ(TypeAndFlags(MOZ_GTK_TAB, MOZ_GTK_TAB_POS_TOP | MOZ_GTK_TAB_FIRST | MOZ_GTK_TAB_BEFORE_SELECTED),
			  TypeAndFlags(Control(WTHEME_TYPE_TAB, 0, WTHEME_ATT_TABPOSTOP | WTHEME_ATT_TABFIRSTSELECTED | WTHEME_ATT_TABLEFTEDGE)));
	EXPECT_EQ(TypeAndFlags(MOZ_GTK_TAB, MOZ_GTK_TAB_POS_BOTTOM), TypeAndFlags(Control(WTHEME_TYPE_TAB, 0, WTHEME_ATT_TABPOSBOTTOM)));
	EXPECT_EQ(TypeAndFlags(MOZ_GTK_TAB, MOZ_GTK_TAB_POS_LEFT), TypeAndFlags(Control(WTHEME_TYPE_TAB, 0, WTHEME_ATT_TABPOSLEFT)));
	EXPECT_EQ(TypeAndFlags(MOZ_GTK_TAB, MOZ_GTK_TAB_POS_RIGHT), TypeAndFlags(Control(WTHEME_TYPE_TAB, 0, WTHEME_ATT_TABPOSRIGHT)));

	// The chosen one does not look pressed. Another does
	MCThemeGtkWidget t_widget;
	t_widget = MCThemeGtkGetWidget(Control(WTHEME_TYPE_TAB, WTHEME_STATE_HILITED | WTHEME_STATE_PRESSED));
	EXPECT_EQ(MOZ_GTK_TAB_POS_TOP | MOZ_GTK_TAB_SELECTED, t_widget . flags);
	EXPECT_EQ(0, t_widget . state . active);
	EXPECT_EQ(1, MCThemeGtkGetWidget(Control(WTHEME_TYPE_TAB, WTHEME_STATE_PRESSED)) . state . active);
}

TEST(theme_widgets, the_gap_of_a_pane)
{
	MCWidgetTabPaneInfo t_gap = { 40, 60 };
	MCWidgetInfo t_info = Control(WTHEME_TYPE_TABPANE);
	t_info . datatype = WTHEME_DATA_TABPANE;
	t_info . data = &t_gap;

	// (The tab's own edges are left out as well)
	MCThemeGtkWidget t_widget;
	t_widget = MCThemeGtkGetWidget(t_info);
	EXPECT_EQ(MOZ_GTK_TABPANELS, t_widget . type);
	EXPECT_EQ(39, t_widget . state . curpos);
	EXPECT_EQ(62, t_widget . state . maxpos);
}

TEST(theme_widgets, arrows)
{
	EXPECT_EQ(TypeAndFlags(MOZ_GTK_SCROLLBAR_BUTTON, GTK_ARROW_UP), TypeAndFlags(Control(WTHEME_TYPE_SCROLLBAR_BUTTON_UP)));
	EXPECT_EQ(TypeAndFlags(MOZ_GTK_SCROLLBAR_BUTTON, GTK_ARROW_DOWN), TypeAndFlags(Control(WTHEME_TYPE_SCROLLBAR_BUTTON_DOWN)));
	EXPECT_EQ(TypeAndFlags(MOZ_GTK_SCROLLBAR_BUTTON, GTK_ARROW_LEFT), TypeAndFlags(Control(WTHEME_TYPE_SCROLLBAR_BUTTON_LEFT)));
	EXPECT_EQ(TypeAndFlags(MOZ_GTK_SCROLLBAR_BUTTON, GTK_ARROW_RIGHT), TypeAndFlags(Control(WTHEME_TYPE_SCROLLBAR_BUTTON_RIGHT)));

	// Of a short scrollbar: the one that the mouse is on
	EXPECT_EQ(TypeAndFlags(MOZ_GTK_SPINBUTTON), TypeAndFlags(Control(WTHEME_TYPE_SMALLSCROLLBAR)));
	EXPECT_EQ(TypeAndFlags(MOZ_GTK_SPINBUTTON, GTK_POS_TOP), TypeAndFlags(Control(WTHEME_TYPE_SMALLSCROLLBAR, 0, 0, WTHEME_PART_ARROW_DEC)));
	EXPECT_EQ(TypeAndFlags(MOZ_GTK_SPINBUTTON, GTK_POS_BOTTOM), TypeAndFlags(Control(WTHEME_TYPE_SMALLSCROLLBAR, 0, 0, WTHEME_PART_ARROW_INC)));
}

TEST(theme_widgets, progress)
{
	EXPECT_EQ(TypeAndFlags(MOZ_GTK_PROGRESSBAR), TypeAndFlags(Control(WTHEME_TYPE_PROGRESSBAR_VERTICAL)));
	EXPECT_EQ(TypeAndFlags(MOZ_GTK_PROGRESSBAR), TypeAndFlags(Control(WTHEME_TYPE_PROGRESSBAR_HORIZONTAL)));
	EXPECT_EQ(TypeAndFlags(MOZ_GTK_PROGRESS_CHUNK, GTK_PROGRESS_LEFT_TO_RIGHT), TypeAndFlags(Control(WTHEME_TYPE_PROGRESSBAR_CHUNK)));
	EXPECT_EQ(TypeAndFlags(MOZ_GTK_PROGRESS_CHUNK, GTK_PROGRESS_BOTTOM_TO_TOP), TypeAndFlags(Control(WTHEME_TYPE_PROGRESSBAR_CHUNK_VERTICAL)));
}

// Nothing is drawn for a label
TEST(theme_widgets, what_the_theme_does_not_draw)
{
	EXPECT_EQ(TypeAndFlags(MOZ_GTK_LABEL), TypeAndFlags(Control(WTHEME_TYPE_BEVELBUTTON)));
	EXPECT_EQ(TypeAndFlags(MOZ_GTK_LABEL), TypeAndFlags(Control(WTHEME_TYPE_SCROLLBAR)));
	EXPECT_EQ(TypeAndFlags(MOZ_GTK_LABEL), TypeAndFlags(Control(WTHEME_TYPE_UNDEFINED)));
}

////////////////////////////////////////////////////////////////////////////////

TEST(theme_appearance, names_of_dark_themes)
{
	EXPECT_TRUE(MCLinuxThemeNameSaysDark("Adwaita-dark"));
	EXPECT_TRUE(MCLinuxThemeNameSaysDark("Yaru-blue-Dark"));
	EXPECT_TRUE(MCLinuxThemeNameSaysDark("DarkCold"));
	EXPECT_TRUE(MCLinuxThemeNameSaysDark("Arc-Darker"));
	EXPECT_FALSE(MCLinuxThemeNameSaysDark("Adwaita"));
	EXPECT_FALSE(MCLinuxThemeNameSaysDark("Dar"));
	EXPECT_FALSE(MCLinuxThemeNameSaysDark(""));
	EXPECT_FALSE(MCLinuxThemeNameSaysDark(NULL));
}

////////////////////////////////////////////////////////////////////////////////

// The pictures that are kept of what a theme draws (lnx-theme-pictures.h). A picture is a
// name here

namespace
{

// The names of the pictures that were taken away, in their order
std::string s_gone;

struct TakeAway
{
	void operator()(std::string *p_picture) const
	{
		s_gone += *p_picture;
		delete p_picture;
	}
};

typedef MCThemePictures<std::string, TakeAway> Pictures;

MCThemePictureKey Key(int32_t p_width = 100, int32_t p_height = 20)
{
	MCThemePictureKey t_key;
	memset(&t_key, 0, sizeof(t_key));
	t_key . widget . type = MOZ_GTK_TABPANELS;
	t_key . width = p_width;
	t_key . height = p_height;
	return t_key;
}

void Keep(Pictures& x_pictures, const MCThemePictureKey& p_key, const char *p_name)
{
	Pictures::PictureRef t_picture(new std::string(p_name));
	x_pictures . Keep(p_key, t_picture);
}

std::string Find(Pictures& x_pictures, const MCThemePictureKey& p_key)
{
	std::string *t_picture;
	t_picture = x_pictures . Find(p_key);
	return t_picture != nil ? *t_picture : "none";
}

} // anonymous namespace

////////////////////////////////////////////////////////////////////////////////

TEST(theme_pictures, the_same_again)
{
	Pictures t_pictures;
	EXPECT_EQ("none", Find(t_pictures, Key()));
	Keep(t_pictures, Key(), "a");
	EXPECT_EQ("a", Find(t_pictures, Key()));
	EXPECT_EQ("a", Find(t_pictures, Key()));
}

TEST(theme_pictures, another_one)
// Whatever is not the same makes another picture. The last two are where the gap in the
// border of a pane is, below the chosen tab: it stayed where it was when another was chosen
{
	Pictures t_pictures;
	Keep(t_pictures, Key(), "a");

	MCThemePictureKey t_keys[12];
	for (auto& t_key : t_keys)
		t_key = Key();
	t_keys[0] . widget . type = MOZ_GTK_BUTTON;
	t_keys[1] . widget . flags = 1;
	t_keys[2] . width = 101;
	t_keys[3] . height = 21;
	t_keys[4] . widget . state . active = 1;
	t_keys[5] . widget . state . focused = 1;
	t_keys[6] . widget . state . inHover = 1;
	t_keys[7] . widget . state . disabled = 1;
	t_keys[8] . widget . state . isDefault = 1;
	t_keys[9] . widget . state . canDefault = 1;
	t_keys[10] . widget . state . curpos = 1;
	t_keys[11] . widget . state . maxpos = 1;
	for (const auto& t_key : t_keys)
		EXPECT_EQ("none", Find(t_pictures, t_key)) << &t_key - t_keys;
	EXPECT_EQ("a", Find(t_pictures, Key()));
}

TEST(theme_pictures, the_oldest_goes)
{
	s_gone = "";
	{
		// (four of these are as many as are kept)
		Pictures t_pictures;
		Keep(t_pictures, Key(2000, 1000), "a");
		Keep(t_pictures, Key(2001, 999), "b");
		Keep(t_pictures, Key(1000, 2000), "c");
		Keep(t_pictures, Key(999, 2001), "d");
		EXPECT_EQ("", s_gone);

		// One that was looked for is not the oldest any more
		EXPECT_EQ("a", Find(t_pictures, Key(2000, 1000)));
		Keep(t_pictures, Key(500, 100), "e");
		EXPECT_EQ("b", s_gone);
		EXPECT_EQ("none", Find(t_pictures, Key(2001, 999)));
		EXPECT_EQ("a", Find(t_pictures, Key(2000, 1000)));

		// A large one needs the place of more than one
		Keep(t_pictures, Key(2000, 2000), "f");
		EXPECT_EQ("bcd", s_gone);
	}
	// (from the newest on, or the other way round)
	EXPECT_EQ(6u, s_gone . length());
}

TEST(theme_pictures, too_large_to_keep)
{
	s_gone = "";
	Pictures t_pictures;
	Keep(t_pictures, Key(), "a");

	Pictures::PictureRef t_picture(new std::string("b"));
	t_pictures . Keep(Key(2001, 2000), t_picture);
	EXPECT_TRUE(t_picture != nil);
	EXPECT_EQ("none", Find(t_pictures, Key(2001, 2000)));
	EXPECT_EQ("a", Find(t_pictures, Key()));

	// (its number of pixels is more than 32 bits can hold)
	t_pictures . Keep(Key(65535, 65535), t_picture);
	EXPECT_TRUE(t_picture != nil);
	EXPECT_EQ("", s_gone);
}

////////////////////////////////////////////////////////////////////////////////

#endif
