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

// The visual style of Windows: which class, part and state of it a control is
// (w32-theme-classes.h, w32-theme-parts.h), and what the engine draws itself: the dark
// controls (w32-theme-dark.h) and the menus

#include "gtest/gtest.h"

#include "prefix.h"

// (the engine of a server draws no controls)
#if defined(_WINDOWS_DESKTOP) && !defined(MODE_SERVER)

#include "engine_with_objects.h"

#include "button.h"
#include "context.h"
#include "graphicscontext.h"
#include "util.h"

#include "w32theme.h"
#include "w32-theme-classes.h"
#include "w32-theme-dark.h"
#include "w32-theme-parts.h"

#include <set>
#include <string>
#include <vector>

////////////////////////////////////////////////////////////////////////////////

namespace
{

// A library whose classes are numbers. It knows which were opened, and which still are
std::vector<std::wstring> s_opened;
std::set<HTHEME> s_open;
bool s_has_a_style = true;

HTHEME WINAPI OpenClass(HWND p_window, LPCWSTR p_name)
{
	s_opened . push_back(p_name);
	if (!s_has_a_style)
		return NULL;
	HTHEME t_class = reinterpret_cast<HTHEME>(s_opened . size());
	s_open . insert(t_class);
	return t_class;
}

HRESULT WINAPI CloseClass(HTHEME p_class)
{
	EXPECT_EQ(1u, s_open . erase(p_class)) << "closed, and not open";
	return S_OK;
}

class ClassesOfAStyle : public ::testing::Test
{
protected:
	void SetUp() override
	{
		s_opened . clear();
		s_open . clear();
		s_has_a_style = true;
		m_library . open_class = OpenClass;
		m_library . close_class = CloseClass;
	}

	OXTWin32ThemeLibrary m_library = {};
};

} // anonymous namespace

TEST_F(ClassesOfAStyle, EachIsOpenedOnceAndClosedOnce)
{
	{
		OXTWin32ThemeClasses t_classes(&m_library);
		EXPECT_TRUE(s_opened . empty()) << "before one was asked for";

		std::set<HTHEME> t_found;
		for (int t_round = 0; t_round < 2; t_round++)
			for (int i = 0; i < kOXTWin32ThemeClassCount; i++)
				t_found . insert(t_classes . Get(OXTWin32ThemeClass(i)));
		EXPECT_EQ(size_t(kOXTWin32ThemeClassCount), t_found . size());
		EXPECT_EQ(size_t(kOXTWin32ThemeClassCount), s_opened . size());

		// Windows has another style now
		t_classes . Close();
		EXPECT_TRUE(s_open . empty());
		EXPECT_EQ(0u, t_found . count(t_classes . Get(kOXTWin32ThemeClassTrackbar))) << "a class of the style before";
		EXPECT_EQ(L"Trackbar", s_opened . back());
	}
	EXPECT_TRUE(s_open . empty()) << "when the theme goes";
}

// The user can turn the style on later
TEST_F(ClassesOfAStyle, WithoutAStyleTheyAreAskedForAgain)
{
	OXTWin32ThemeClasses t_classes(&m_library);
	s_has_a_style = false;
	EXPECT_EQ(NULL, t_classes . Get(kOXTWin32ThemeClassButton));
	s_has_a_style = true;
	EXPECT_NE(HTHEME(NULL), t_classes . Get(kOXTWin32ThemeClassButton));
}

TEST_F(ClassesOfAStyle, NothingDrawsWhatHasNoClass)
{
	OXTWin32ThemeClasses t_classes(&m_library);
	EXPECT_EQ(NULL, t_classes . Get(OXTWin32ThemeGetClassOf(WTHEME_TYPE_PULLDOWN)));
	EXPECT_EQ(NULL, t_classes . Get(OXTWin32ThemeGetClassOf(WTHEME_TYPE_MENU)));
	EXPECT_TRUE(s_opened . empty());

	OXTWin32ThemeClasses t_without_library(nullptr);
	EXPECT_EQ(NULL, t_without_library . Get(kOXTWin32ThemeClassButton));
}

TEST_F(ClassesOfAStyle, TheirNames)
{
	const struct { Widget_Type type; const wchar_t *name; } kControls[] =
	{
		{ WTHEME_TYPE_PUSHBUTTON, L"Button" },
		{ WTHEME_TYPE_CHECKBOX, L"Button" },
		{ WTHEME_TYPE_GROUP_FRAME, L"Button" },
		{ WTHEME_TYPE_OPTIONBUTTON, L"Combobox" },
		{ WTHEME_TYPE_COMBOBUTTON, L"Combobox" },
		{ WTHEME_TYPE_COMBOTEXT, L"Edit" },
		{ WTHEME_TYPE_TEXTFIELD_FRAME, L"Edit" },
		{ WTHEME_TYPE_PROGRESSBAR_CHUNK, L"Progress" },
		{ WTHEME_TYPE_SCROLLBAR_GRIPPER_VERTICAL, L"Scrollbar" },
		{ WTHEME_TYPE_SMALLSCROLLBAR, L"Spin" },
		{ WTHEME_TYPE_SPIN, L"Spin" },
		{ WTHEME_TYPE_TABPANE, L"Tab" },
		{ WTHEME_TYPE_TOOLTIP, L"Tooltip" },
		{ WTHEME_TYPE_SLIDER_THUMB_HORIZONTAL, L"Trackbar" },
	};
	for (const auto& t_control : kControls)
	{
		OXTWin32ThemeClasses t_classes(&m_library);
		t_classes . Get(OXTWin32ThemeGetClassOf(t_control . type));
		EXPECT_EQ(t_control . name, s_opened . back()) << "of the control " << t_control . type;
	}
}

// (Every Windows since XP has it)
TEST(windows_theme, the_library_is_there)
{
	const OXTWin32ThemeLibrary *t_library = OXTWin32ThemeGetLibrary();
	ASSERT_NE(nullptr, t_library);
	EXPECT_EQ(t_library, OXTWin32ThemeGetLibrary());
	EXPECT_NE(nullptr, t_library -> open_class);
	EXPECT_NE(nullptr, t_library -> close_class);
	EXPECT_NE(nullptr, t_library -> draw_background);
	EXPECT_NE(nullptr, t_library -> get_content_rect);
	EXPECT_NE(nullptr, t_library -> get_part_size);
	EXPECT_NE(nullptr, t_library -> get_region);
}

////////////////////////////////////////////////////////////////////////////////

namespace
{

// "part state", or "" for what the style does not draw
std::string PartAndState(Widget_Type p_type, uint4 p_state, Widget_Part p_part = WTHEME_PART_UNDEFINED)
{
	OXTWidgetInfo t_info = {};
	t_info . type = p_type;
	t_info . state = p_state;
	t_info . part = p_part;
	int4 t_part, t_state;
	if (!OXTWin32ThemeGetPartAndState(t_info, t_part, t_state))
		return "";
	return std::to_string(t_part) + " " + std::to_string(t_state);
}

const uint4 kHover = WTHEME_STATE_HOVER;
const uint4 kPressed = WTHEME_STATE_PRESSED;
const uint4 kDisabled = WTHEME_STATE_DISABLED;
const uint4 kHilited = WTHEME_STATE_HILITED;
const uint4 kFocus = WTHEME_STATE_HASFOCUS;
const uint4 kDefault = WTHEME_STATE_HASDEFAULT;

} // anonymous namespace

TEST(windows_theme, states_of_a_push_button)
{
	EXPECT_EQ("1 1", PartAndState(WTHEME_TYPE_PUSHBUTTON, 0));
	EXPECT_EQ("1 2", PartAndState(WTHEME_TYPE_PUSHBUTTON, kHover));
	EXPECT_EQ("1 3", PartAndState(WTHEME_TYPE_PUSHBUTTON, kHover | kPressed));
	EXPECT_EQ("1 1", PartAndState(WTHEME_TYPE_PUSHBUTTON, kPressed)) << "the mouse has gone off it";
	EXPECT_EQ("1 4", PartAndState(WTHEME_TYPE_PUSHBUTTON, kDisabled | kHover | kPressed | kDefault | kFocus));
	EXPECT_EQ("1 5", PartAndState(WTHEME_TYPE_PUSHBUTTON, kDefault));
	EXPECT_EQ("1 2", PartAndState(WTHEME_TYPE_PUSHBUTTON, kDefault | kHover));
	EXPECT_EQ("1 5", PartAndState(WTHEME_TYPE_PUSHBUTTON, kFocus | kHover));
	EXPECT_EQ("1 3", PartAndState(WTHEME_TYPE_PUSHBUTTON, kFocus | kHover | kPressed));
}

TEST(windows_theme, states_of_check_boxes_and_radio_buttons)
{
	EXPECT_EQ("3 1", PartAndState(WTHEME_TYPE_CHECKBOX, 0));
	EXPECT_EQ("3 5", PartAndState(WTHEME_TYPE_CHECKBOX, kHilited));
	EXPECT_EQ("3 6", PartAndState(WTHEME_TYPE_CHECKBOX, kHilited | kHover));
	EXPECT_EQ("3 8", PartAndState(WTHEME_TYPE_CHECKBOX, kHilited | kDisabled));
	EXPECT_EQ("2 3", PartAndState(WTHEME_TYPE_RADIOBUTTON, kHover | kPressed));
	EXPECT_EQ("2 7", PartAndState(WTHEME_TYPE_RADIOBUTTON, kHover | kPressed | kHilited));
}

TEST(windows_theme, states_of_a_field)
{
	EXPECT_EQ("1 1", PartAndState(WTHEME_TYPE_TEXTFIELD_FRAME, 0));
	EXPECT_EQ("1 5", PartAndState(WTHEME_TYPE_TEXTFIELD_FRAME, kFocus));
	EXPECT_EQ("1 6", PartAndState(WTHEME_TYPE_TEXTFIELD_FRAME, kFocus | WTHEME_STATE_READONLY));
	EXPECT_EQ("1 4", PartAndState(WTHEME_TYPE_TEXTFIELD_FRAME, kDisabled | WTHEME_STATE_READONLY));
	EXPECT_EQ("1 2", PartAndState(WTHEME_TYPE_COMBOTEXT, kHover));
}

TEST(windows_theme, states_of_tabs)
{
	EXPECT_EQ("4 1", PartAndState(WTHEME_TYPE_TAB, 0));
	EXPECT_EQ("4 2", PartAndState(WTHEME_TYPE_TAB, kHover));
	EXPECT_EQ("5 3", PartAndState(WTHEME_TYPE_TAB, kHilited));
	EXPECT_EQ("4 4", PartAndState(WTHEME_TYPE_TAB, kHilited | kDisabled));
	EXPECT_EQ("9 1", PartAndState(WTHEME_TYPE_TABPANE, kHover | kDisabled));
}

// (The number for the mouse over another part of the scrollbar is behind those of all four)
TEST(windows_theme, states_of_the_arrows_of_a_scrollbar)
{
	const uint4 t_near = WTHEME_STATE_CONTROL_HOVER;
	EXPECT_EQ("1 1", PartAndState(WTHEME_TYPE_SCROLLBAR_BUTTON_UP, 0));
	EXPECT_EQ("1 6", PartAndState(WTHEME_TYPE_SCROLLBAR_BUTTON_DOWN, kHover | t_near));
	EXPECT_EQ("1 11", PartAndState(WTHEME_TYPE_SCROLLBAR_BUTTON_LEFT, kHover | kPressed | t_near));
	EXPECT_EQ("1 16", PartAndState(WTHEME_TYPE_SCROLLBAR_BUTTON_RIGHT, kDisabled | t_near));
	EXPECT_EQ("1 17", PartAndState(WTHEME_TYPE_SCROLLBAR_BUTTON_UP, t_near));
	EXPECT_EQ("1 20", PartAndState(WTHEME_TYPE_SCROLLBAR_BUTTON_RIGHT, t_near));
}

TEST(windows_theme, states_of_thumbs_and_tracks)
{
	// A thumb is still held when the mouse has gone off it, a track is not
	EXPECT_EQ("3 3", PartAndState(WTHEME_TYPE_SCROLLBAR_THUMB_VERTICAL, kPressed));
	EXPECT_EQ("2 5", PartAndState(WTHEME_TYPE_SCROLLBAR_THUMB_HORIZONTAL, WTHEME_STATE_CONTROL_HOVER));
	EXPECT_EQ("8 4", PartAndState(WTHEME_TYPE_SCROLLBAR_GRIPPER_HORIZONTAL, kDisabled | kPressed));
	EXPECT_EQ("7 1", PartAndState(WTHEME_TYPE_SCROLLBAR_TRACK_VERTICAL, kPressed));
	EXPECT_EQ("7 3", PartAndState(WTHEME_TYPE_SCROLLBAR_TRACK_VERTICAL, kPressed | kHover));
	EXPECT_EQ("4 1", PartAndState(WTHEME_TYPE_SCROLLBAR_TRACK_HORIZONTAL, kHover));

	EXPECT_EQ("4 3", PartAndState(WTHEME_TYPE_SLIDER_THUMB_HORIZONTAL, kPressed));
	EXPECT_EQ("8 5", PartAndState(WTHEME_TYPE_SLIDER_THUMB_VERTICAL, kDisabled));
	EXPECT_EQ("2 4", PartAndState(WTHEME_TYPE_SLIDER_TRACK_VERTICAL, kDisabled));

	EXPECT_EQ("1 1", PartAndState(WTHEME_TYPE_SPIN, 0, WTHEME_PART_SPIN_ARROW_UP));
	EXPECT_EQ("2 2", PartAndState(WTHEME_TYPE_SPIN, kHover, WTHEME_PART_SPIN_ARROW_DOWN));
	EXPECT_EQ("3 1", PartAndState(WTHEME_TYPE_SPIN, 0, WTHEME_PART_SPIN_ARROW_RIGHT));
	EXPECT_EQ("4 4", PartAndState(WTHEME_TYPE_SPIN, kDisabled, WTHEME_PART_SPIN_ARROW_LEFT));
}

TEST(windows_theme, what_is_drawn_in_its_parts_has_no_number)
{
	EXPECT_EQ("0 0", PartAndState(WTHEME_TYPE_SCROLLBAR, kHover));
	EXPECT_EQ("0 0", PartAndState(WTHEME_TYPE_OPTIONBUTTON, kPressed));
	EXPECT_EQ("", PartAndState(WTHEME_TYPE_MENU, 0));
}

////////////////////////////////////////////////////////////////////////////////

namespace
{

class ScreenWithAppearance : public OXTUIDC
{
public:
	bool is_dark = true;

	void getsystemappearance(OXTSystemAppearance& r_appearance) override
	{
		r_appearance = is_dark ? kOXTSystemAppearanceDark : kOXTSystemAppearanceLight;
	}
};

// What is drawn, and the grey of any pixel of it
class DrawnByTheEngine : public EngineWithObjects
{
protected:
	static const uint32_t kWidth = 60, kHeight = 40;

	void SetUp() override
	{
		EngineWithObjects::SetUp();
		delete OXTscreen;
		m_screen = new ScreenWithAppearance;
		OXTScreenReplace(m_screen);
		OXTscreen -> background_pixel . red = OXTscreen -> background_pixel . green = OXTscreen -> background_pixel . blue = 0x2020;
		OXTscreen -> gray_pixel . red = OXTscreen -> gray_pixel . green = OXTscreen -> gray_pixel . blue = 0x8989;
		OXTGContextRef t_context;
		ASSERT_TRUE(OXTGContextCreateWithPixels(kWidth, kHeight, kWidth * sizeof(uint32_t), m_pixels, true, t_context));
		m_dc = new OXTGraphicsContext(t_context);
		OXTGContextRelease(t_context);
	}

	void TearDown() override
	{
		delete m_dc;
		EngineWithObjects::TearDown();
	}

	// (The background of a picture without one is -1)
	int grey_at(int p_x, int p_y) const
	{
		uint32_t t_pixel = m_pixels[p_y * kWidth + p_x];
		if (t_pixel >> 24 == 0)
			return -1;
		EXPECT_EQ(t_pixel & 0xff, (t_pixel >> 8) & 0xff) << "no grey at " << p_x << "," << p_y;
		EXPECT_EQ(t_pixel & 0xff, (t_pixel >> 16) & 0xff) << "no grey at " << p_x << "," << p_y;
		return t_pixel & 0xff;
	}

	bool draw(Widget_Type p_type, uint4 p_state, const OXTRectangle& p_rect, Widget_Part p_part = WTHEME_PART_UNDEFINED)
	{
		OXTWidgetInfo t_info = {};
		t_info . type = p_type;
		t_info . state = p_state;
		t_info . part = p_part;
		return OXTWin32ThemeDrawDark(m_dc, t_info, p_rect);
	}

	ScreenWithAppearance *m_screen;
	OXTGraphicsContext *m_dc = nullptr;
	uint32_t m_pixels[kWidth * kHeight] = {};
};

} // anonymous namespace

TEST_F(DrawnByTheEngine, OnlyInTheDarkAppearance)
{
	m_screen -> is_dark = false;
	EXPECT_FALSE(draw(WTHEME_TYPE_PUSHBUTTON, 0, OXTU_make_rect(0, 0, 40, 20)));
	EXPECT_EQ(-1, grey_at(10, 10));

	m_screen -> is_dark = true;
	EXPECT_TRUE(draw(WTHEME_TYPE_PUSHBUTTON, 0, OXTU_make_rect(0, 0, 40, 20)));
	EXPECT_EQ(0x89, grey_at(0, 10)) << "its border";
	EXPECT_EQ(0x20, grey_at(10, 10));
	EXPECT_EQ(-1, grey_at(50, 10));

	// Windows' own are good enough in a dark window
	EXPECT_FALSE(draw(WTHEME_TYPE_CHECKBOX, 0, OXTU_make_rect(0, 0, 13, 13)));
	EXPECT_FALSE(draw(WTHEME_TYPE_TEXTFIELD_FRAME, 0, OXTU_make_rect(0, 0, 40, 20)));
}

TEST_F(DrawnByTheEngine, AScrollbar)
{
	// The thumb is a little narrower than its track
	draw(WTHEME_TYPE_SCROLLBAR_TRACK_VERTICAL, 0, OXTU_make_rect(0, 0, 16, 40));
	draw(WTHEME_TYPE_SCROLLBAR_THUMB_VERTICAL, 0, OXTU_make_rect(0, 10, 16, 20));
	EXPECT_EQ(0x17, grey_at(8, 5));
	EXPECT_EQ(0x17, grey_at(0, 20));
	EXPECT_EQ(0x4D, grey_at(1, 20));
	EXPECT_EQ(0x4D, grey_at(14, 20));
	EXPECT_EQ(0x17, grey_at(15, 20));

	draw(WTHEME_TYPE_SCROLLBAR_THUMB_VERTICAL, kHover, OXTU_make_rect(0, 10, 16, 20));
	EXPECT_EQ(0x7A, grey_at(8, 20));
	draw(WTHEME_TYPE_SCROLLBAR_THUMB_VERTICAL, kPressed, OXTU_make_rect(0, 10, 16, 20));
	EXPECT_EQ(0x9E, grey_at(8, 20));
	draw(WTHEME_TYPE_SCROLLBAR_THUMB_VERTICAL, kDisabled | kPressed, OXTU_make_rect(0, 10, 16, 20));
	EXPECT_EQ(0x30, grey_at(8, 20));

	// There is nothing on it
	EXPECT_TRUE(draw(WTHEME_TYPE_SCROLLBAR_GRIPPER_VERTICAL, 0, OXTU_make_rect(4, 16, 8, 8)));
	EXPECT_EQ(0x30, grey_at(8, 20));
}

// The tip of an arrow has less around it than its other side
TEST_F(DrawnByTheEngine, ArrowsPointWhereTheyGo)
{
	const struct { Widget_Type type; Widget_Part part; int tip_x, tip_y; } kArrows[] =
	{
		{ WTHEME_TYPE_SCROLLBAR_BUTTON_UP, WTHEME_PART_UNDEFINED, 0, -1 },
		{ WTHEME_TYPE_SCROLLBAR_BUTTON_DOWN, WTHEME_PART_UNDEFINED, 0, 1 },
		{ WTHEME_TYPE_SCROLLBAR_BUTTON_LEFT, WTHEME_PART_UNDEFINED, -1, 0 },
		{ WTHEME_TYPE_SCROLLBAR_BUTTON_RIGHT, WTHEME_PART_UNDEFINED, 1, 0 },
		{ WTHEME_TYPE_SPIN, WTHEME_PART_SPIN_ARROW_UP, 0, -1 },
		{ WTHEME_TYPE_SPIN, WTHEME_PART_SPIN_ARROW_DOWN, 0, 1 },
		{ WTHEME_TYPE_SPIN, WTHEME_PART_SPIN_ARROW_LEFT, -1, 0 },
		{ WTHEME_TYPE_SPIN, WTHEME_PART_SPIN_ARROW_RIGHT, 1, 0 },
	};
	for (const auto& t_arrow : kArrows)
	{
		draw(t_arrow . type, 0, OXTU_make_rect(0, 0, 20, 20), t_arrow . part);
		int t_back = grey_at(2, 2);

		// How far its middle line goes to each side, and how wide it is there
		int t_wide_at_tip = 0, t_wide_at_other_side = 0;
		for (int i = 1; i < 19; i++)
		{
			int t_across_x = t_arrow . tip_x == 0 ? i : 10, t_across_y = t_arrow . tip_x == 0 ? 10 : i;
			t_wide_at_tip += grey_at(t_across_x + t_arrow . tip_x, t_across_y + t_arrow . tip_y) > t_back;
			t_wide_at_other_side += grey_at(t_across_x - t_arrow . tip_x, t_across_y - t_arrow . tip_y) > t_back;
		}
		EXPECT_LT(t_wide_at_tip, t_wide_at_other_side) << "of the control " << t_arrow . type << ", part " << t_arrow . part;
	}

	// A very small button has none
	draw(WTHEME_TYPE_SCROLLBAR_BUTTON_UP, 0, OXTU_make_rect(0, 0, 7, 7));
	for (int y = 0; y < 7; y++)
		for (int x = 0; x < 7; x++)
			EXPECT_EQ(0x17, grey_at(x, y));
}

// The chosen tab opens into the pane
TEST_F(DrawnByTheEngine, Tabs)
{
	draw(WTHEME_TYPE_TABPANE, 0, OXTU_make_rect(0, 19, 60, 21));
	draw(WTHEME_TYPE_TAB, 0, OXTU_make_rect(0, 0, 20, 20));
	draw(WTHEME_TYPE_TAB, kHilited, OXTU_make_rect(20, 0, 20, 20));
	EXPECT_EQ(0x2D, grey_at(10, 10));
	EXPECT_EQ(0x89, grey_at(10, 18));
	EXPECT_EQ(0x89, grey_at(10, 19));
	EXPECT_EQ(0x20, grey_at(30, 10));
	EXPECT_EQ(0x20, grey_at(30, 19));
	EXPECT_EQ(0x89, grey_at(50, 19));
	EXPECT_EQ(0x20, grey_at(30, 30));
}

// An option menu keeps 20 pixels free for its arrow, and a combo box as many as it is high
TEST_F(DrawnByTheEngine, ButtonsOfMenusHaveAnArrow)
{
	draw(WTHEME_TYPE_OPTIONBUTTON, 0, OXTU_make_rect(0, 0, 60, 20));
	EXPECT_EQ(0xC8, grey_at(49, 9));
	EXPECT_EQ(0x20, grey_at(30, 9));
	draw(WTHEME_TYPE_COMBO, kDisabled, OXTU_make_rect(0, 0, 60, 32));
	EXPECT_EQ(0x70, grey_at(44, 15));
	EXPECT_EQ(0x20, grey_at(55, 15));
}

////////////////////////////////////////////////////////////////////////////////

TEST_F(DrawnByTheEngine, MenusAreDarkOrLight)
{
	OXTNativeTheme t_theme;
	const OXTRectangle t_menu = OXTU_make_rect(0, 0, 60, 40);

	EXPECT_TRUE(t_theme . drawmenubackground(m_dc, t_menu, t_menu, false));
	EXPECT_EQ(0x40, grey_at(0, 20));
	EXPECT_EQ(0x20, grey_at(1, 20));

	m_screen -> is_dark = false;
	EXPECT_TRUE(t_theme . drawmenubackground(m_dc, t_menu, t_menu, false));
	EXPECT_EQ(0xC0, grey_at(0, 20));
	EXPECT_EQ(0xF0, grey_at(1, 20));
	EXPECT_TRUE(t_theme . drawmenubarbackground(m_dc, t_menu, t_menu, false));
	EXPECT_EQ(0xF0, grey_at(0, 20));
}

TEST_F(DrawnByTheEngine, ItemsOfMenus)
{
	OXTNativeTheme t_theme;
	const OXTRectangle t_item = OXTU_make_rect(0, 0, 60, 20);

	OXTButton *t_button = new OXTButton;
	t_button -> setrect(t_item);
	t_button -> setmenucontrol(MENUCONTROL_ITEM);
	EXPECT_TRUE(t_theme . drawmenuitembackground(m_dc, t_item, t_button, nil));
	EXPECT_EQ(-1, grey_at(5, 11)) << "one that is not checked";

	t_button -> setstate(True, CS_HILITED);
	EXPECT_TRUE(t_theme . drawmenuitembackground(m_dc, t_item, t_button, nil));
	EXPECT_EQ(0xFF, grey_at(6, 13));
	m_screen -> is_dark = false;
	EXPECT_TRUE(t_theme . drawmenuitembackground(m_dc, t_item, t_button, nil));
	EXPECT_EQ(0, grey_at(6, 13));

	// A line between two items
	t_button -> setstate(False, CS_HILITED);
	t_button -> setmenucontrol(MENUCONTROL_SEPARATOR);
	EXPECT_TRUE(t_theme . drawmenuitembackground(m_dc, t_item, t_button, nil));
	EXPECT_EQ(0xC0, grey_at(30, 10));
	EXPECT_EQ(-1, grey_at(30, 11));
	EXPECT_EQ(-1, grey_at(1, 10));

	// One with colours of its own, when the pointer is on it and when it is not
	t_button -> setmenucontrol(MENUCONTROL_ITEM);
	t_button -> setstate(True, CS_HILITED);
	OXTThemeMenuHilite t_hilite;
	t_hilite . back . red = t_hilite . back . green = t_hilite . back . blue = 0x5050;
	t_hilite . words . red = t_hilite . words . green = t_hilite . words . blue = 0xD0D0;
	EXPECT_TRUE(t_theme . drawmenuitembackground(m_dc, t_item, t_button, &t_hilite));
	EXPECT_EQ(0, grey_at(6, 13));
	t_button -> setstate(True, CS_ARMED);
	EXPECT_TRUE(t_theme . drawmenuitembackground(m_dc, t_item, t_button, &t_hilite));
	EXPECT_EQ(0x50, grey_at(30, 5));
	EXPECT_EQ(0xD0, grey_at(6, 13));
	delete t_button;
}

TEST_F(DrawnByTheEngine, ColorsOfMenus)
{
	OXTNativeTheme t_theme;
	const struct { Widget_Color which; const char *dark; const char *light; } kColors[] =
	{
		{ WCOLOR_TEXT, "255,255,255", "0,0,0" },
		{ WCOLOR_HILIGHT, "255,0,0", "255,0,0" },
		{ WCOLOR_BACK, "32,32,32", "240,240,240" },
		{ WCOLOR_BORDER, "155,155,155", "155,155,155" },
	};
	for (const auto& t_color : kColors)
	{
		OXTAutoStringRef t_dark, t_light;
		m_screen -> is_dark = true;
		t_theme . getmenucolor(t_color . which, &t_dark);
		EXPECT_TRUE(OXTStringIsEqualToCString(*t_dark, t_color . dark, kOXTStringOptionCompareExact)) << t_color . dark;
		m_screen -> is_dark = false;
		t_theme . getmenucolor(t_color . which, &t_light);
		EXPECT_TRUE(OXTStringIsEqualToCString(*t_light, t_color . light, kOXTStringOptionCompareExact)) << t_color . light;
	}
}

#endif
