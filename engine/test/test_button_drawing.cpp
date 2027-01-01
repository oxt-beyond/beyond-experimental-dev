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

#include "engine_with_objects.h"
#include "recorded_drawing.h"

#include "button.h"
#include "exec.h"
#include "font.h"
#include "foundation-system.h"
#include "graphics.h"
#include "group.h"
#include "image.h"
#include "imagebitmap.h"
#include "imagelist.h"
#include "lockmessages.h"
#include "oxttheme.h"
#include "platform.h"
#include "scriptpt.h"
#include "templateobjects.h"
#include "util.h"

#include <cmath>
#include <cstring>
#include <map>
#include <set>
#include <sstream>

// What a button looks like (OXTButton::draw and OXTButton::drawtabs): each style, in each of the
// looks that the engine draws itself, and with a theme that says what it was asked to draw. The
// drawing is text here (recorded_drawing.h), and so it is the same on every system.

namespace
{

// The colours that a button takes from its stack
const struct { const char *property; uint8_t red, green, blue; } k_colours[] =
{
	{"foreColor", 32, 32, 48},
	{"backColor", 224, 224, 208},
	{"hiliteColor", 32, 64, 160},
	{"borderColor", 48, 0, 0},
	{"topColor", 255, 255, 240},
	{"bottomColor", 112, 112, 96},
	{"shadowColor", 176, 176, 160},
	{"focusColor", 160, 32, 32},
};

OXTColor colour_of(uint8_t p_red, uint8_t p_green, uint8_t p_blue)
{
	OXTColor t_colour;
	t_colour . red = p_red * 257;
	t_colour . green = p_green * 257;
	t_colour . blue = p_blue * 257;
	return t_colour;
}

// A button, whose letters are as high as a test says
class TestButton : public OXTButton
{
public:
	void use_font(OXTFontRef p_font)
	{
		OXTFontRelease(m_font);
		m_font = OXTFontRetain(p_font);
	}
};

// A theme that writes down what it has to draw, and what it is told of it
class TestTheme : public OXTTheme
{
public:
	uint2 id = LF_NATIVEGTK;
	uint2 family = LF_WIN95;
	std::set<int> not_drawn;
	std::map<int, int4> metrics;
	std::set<int> properties;
	bool menu_items = false;
	bool metal = false;
	bool focus = false;

	uint2 getthemeid() override { return id; }
	uint2 getthemefamilyid() override { return family; }
	int4 getmetric(Widget_Metric p_metric) override { auto t_found = metrics . find(p_metric); return t_found != metrics . end() ? t_found -> second : 0; }
	Boolean iswidgetsupported(Widget_Type p_type) override { return not_drawn . count(p_type) == 0; }
	Boolean getthemepropbool(Widget_ThemeProps p_property) override { return properties . count(p_property) != 0; }

	void getwidgetrect(const OXTWidgetInfo&, Widget_Metric p_metric, const OXTRectangle& p_rect, OXTRectangle& r_rect) override
	{
		r_rect = p_metric == WTHEME_METRIC_PARTSIZE ? OXTRectangleMake(p_rect . x + p_rect . width - 16, p_rect . y, 16, p_rect . height) : OXTU_reduce_rect(p_rect, 2);
	}

	Boolean drawwidget(OXTDC *p_dc, const OXTWidgetInfo& p_info, const OXTRectangle& p_rect) override
	{
		std::string t_line = "theme: " + widget(p_info . type) + " " + RecordedDrawing::rect(p_rect);
		if (p_info . part != WTHEME_PART_UNDEFINED && p_info . part != WTHEME_PART_ALL)
			t_line += ", part " + std::to_string(p_info . part);
		static const std::pair<uint4, const char *> k_states[] =
			{{WTHEME_STATE_DISABLED, "disabled"}, {WTHEME_STATE_PRESSED, "pressed"}, {WTHEME_STATE_HILITED, "hilited"}, {WTHEME_STATE_HASDEFAULT, "default"},
			 {WTHEME_STATE_HOVER, "under the mouse"}, {WTHEME_STATE_HASFOCUS, "focused"}, {WTHEME_STATE_READONLY, "read only"}, {WTHEME_STATE_SUPPRESSDEFAULT, "no default"}};
		for(const auto& t_state : k_states)
			if (p_info . state & t_state . first)
				t_line += std::string(", ") + t_state . second;
		static const std::pair<uint4, const char *> k_attributes[] =
			{{WTHEME_ATT_TABRIGHTEDGE, "right of the chosen one"}, {WTHEME_ATT_TABLEFTEDGE, "left of the chosen one"}, {WTHEME_ATT_TABFIRSTSELECTED, "first chosen"}, {WTHEME_ATT_FIRSTTAB, "first"}, {WTHEME_ATT_LASTTAB, "last"}};
		for(const auto& t_attribute : k_attributes)
			if (p_info . attributes & t_attribute . first)
				t_line += std::string(", ") + t_attribute . second;
		if (p_info . datatype == WTHEME_DATA_TABPANE && p_info . data != nil)
		{
			const OXTWidgetTabPaneInfo *t_gap = (const OXTWidgetTabPaneInfo *)p_info . data;
			t_line += ", open from " + std::to_string(t_gap -> gap_start) + " for " + std::to_string(t_gap -> gap_length);
		}
		static_cast<RecordedDrawing *>(p_dc) -> say(t_line);
		return True;
	}

	bool drawmenuheaderbackground(OXTContext *p_dc, const OXTRectangle& p_dirty, OXTButton *, const OXTThemeMenuHilite *) override { return menu_items && said(p_dc, "menu header " + RecordedDrawing::rect(p_dirty)); }
	bool drawmenuitembackground(OXTContext *p_dc, const OXTRectangle& p_dirty, OXTButton *, const OXTThemeMenuHilite *) override { return menu_items && said(p_dc, "menu item " + RecordedDrawing::rect(p_dirty)); }
	bool drawfocusborder(OXTContext *p_dc, const OXTRectangle&, const OXTRectangle& p_rect) override { return focus && said(p_dc, "focus " + RecordedDrawing::rect(p_rect)); }
	bool drawmetalbackground(OXTContext *p_dc, const OXTRectangle&, const OXTRectangle& p_rect, OXTObject *) override { return metal && said(p_dc, "metal " + RecordedDrawing::rect(p_rect)); }

private:
	static bool said(OXTContext *p_dc, const std::string& p_what)
	{
		static_cast<RecordedDrawing *>(p_dc) -> say("theme: " + p_what);
		return true;
	}

	static std::string widget(Widget_Type p_type)
	{
		switch(p_type)
		{
		case WTHEME_TYPE_CHECKBOX: return "check box";
		case WTHEME_TYPE_RADIOBUTTON: return "radio button";
		case WTHEME_TYPE_PUSHBUTTON: return "push button";
		case WTHEME_TYPE_BEVELBUTTON: return "bevel button";
		case WTHEME_TYPE_OPTIONBUTTON: return "option button";
		case WTHEME_TYPE_COMBO: return "combo box";
		case WTHEME_TYPE_PULLDOWN: return "pulldown";
		case WTHEME_TYPE_TAB: return "tab";
		case WTHEME_TYPE_TABPANE: return "tab pane";
		case WTHEME_TYPE_MENUITEMHIGHLIGHT: return "menu hilite";
		case WTHEME_TYPE_ARROW: return "arrow";
		default: return "widget " + std::to_string(p_type);
		}
	}
};

////////////////////////////////////////////////////////////////////////////////

#if defined(TARGET_PLATFORM_LINUX) && !defined(TARGET_SUBPLATFORM_ANDROID)
extern "C" int initialise_weak_link_glib();
extern "C" int initialise_weak_link_gobject();
#endif

class button_drawing : public EngineWithObjects
{
protected:
	// The letters of every button here go 12 points up from their line, and 4 down
	enum { kUp = 12, kDown = 4 };

	void SetUp() override
	{
		EngineWithObjects::SetUp();
		ASSERT_TRUE(OXTSInitialize());
		X_initialize_names();
#if defined(TARGET_PLATFORM_LINUX) && !defined(TARGET_SUBPLATFORM_ANDROID)
		// (Pango is loaded with the list of fonts)
		ASSERT_TRUE(initialise_weak_link_glib() != 0 && initialise_weak_link_gobject() != 0);
#endif
		OXTGraphicsInitialize();
		ASSERT_TRUE(OXTFontInitialize());
		OXTPatternsInitialize();
		// (those of a Mac's radio buttons)
		OXTTemplatesGetButton() -> allocicons();

		// (No script is told of what is made here)
		OXTMessagesLocked t_locked;
		m_stack = make_stack();
		m_stack -> setparent(OXTdispatcher);
		m_stack -> setname_cstring("Host");
		m_stack -> appendcard(make_card(m_stack, "a"));
		m_stack -> setrect(OXTRectangleMake(0, 0, 400, 300));
		m_stack -> getcards() -> setrect(OXTRectangleMake(0, 0, 400, 300));
		OXTdispatcher -> appendstack(m_stack);
		for(const auto& t_colour : k_colours)
			set(m_stack, t_colour . property, std::to_string(t_colour . red) + "," + std::to_string(t_colour . green) + "," + std::to_string(t_colour . blue));
		set(m_stack, "textFont", "Arial");
		set(m_stack, "textSize", "12");

		OXTImage *t_icon = new OXTImage;
		OXTImageBitmap *t_bitmap = nil;
		ASSERT_TRUE(OXTImageBitmapCreate(16, 12, t_bitmap));
		OXTImageBitmapSet(t_bitmap, OXTGPixelPackNative(200, 100, 50, 255));
		t_icon -> setbitmap(t_bitmap, 1.0);
		OXTImageFreeBitmap(t_bitmap);
		add(t_icon, 1001, OXTRectangleMake(0, 0, 16, 12));

		m_menu_bar = new OXTGroup;
		add(m_menu_bar, 1003, OXTRectangleMake(0, 0, 400, 300));
		set(m_menu_bar, "name", "Bar");
		set(m_stack, "menubar", "Bar");

		ASSERT_TRUE(OXTFontCreate(OXTNAME("Arial"), 0, 12, m_system_font));
		m_metrics = *OXTFontGetFontStruct(m_system_font);
		m_metrics . m_ascent = kUp;
		m_metrics . m_descent = kDown;
		m_metrics . m_leading = 0;
		ASSERT_TRUE(OXTFontCreateWithFontStruct(OXTNAME("Arial"), 0, 12, &m_metrics, m_font));
	}

	void TearDown() override
	{
		OXTThemeSetCurrent(nil, LF_MOTIF);
		OXTFontRelease(m_font);
		OXTFontRelease(m_system_font);
		EngineWithObjects::TearDown();
		OXTPatternsFinalize();
		OXTFontFinalize();
		OXTGraphicsFinalize();
	}

	// As "set the <name> of it to <value>" does
	static void set(OXTObject *p_object, const std::string& p_property, const std::string& p_value)
	{
		OXTAutoStringRef t_name, t_value;
		ASSERT_TRUE(OXTStringCreateWithCString(p_property . c_str(), &t_name) && OXTStringCreateWithCString(p_value . c_str(), &t_value));
		const LT *t_word = nil;
		OXTScriptPoint sp(*t_name);
		Symbol_type t_type;
		ASSERT_EQ(PS_NORMAL, sp . next(t_type)) << p_property;
		ASSERT_EQ(PS_NORMAL, sp . lookup(SP_FACTOR, t_word)) << p_property;
		ASSERT_EQ(TT_PROPERTY, t_word -> type) << p_property;
		OXTExecContext ctxt(p_object, nil, nil);
		p_object -> setstringprop(ctxt, 0, (Properties)t_word -> which, False, *t_value);
		ASSERT_FALSE(ctxt . HasError()) << p_property << ": " << p_value;
	}

	static void cast_shadow(OXTObject *p_object)
	{
		OXTExecValue t_value;
		t_value . stringref_value = OXTValueRetain(OXTSTR("5"));
		t_value . type = kOXTExecValueTypeStringRef;
		OXTExecContext ctxt(p_object, nil, nil);
		ASSERT_TRUE(p_object -> setprop(ctxt, 0, P_BITMAP_EFFECT_DROP_SHADOW, OXTNAME("distance"), False, t_value));
	}

	void add(OXTControl *p_control, uint32_t p_id, const OXTRectangle& p_rect)
	{
		p_control -> setparent(m_stack -> getcards());
		p_control -> setid(p_id);
		p_control -> setrect(p_rect);
		m_stack -> appendcontrol(p_control);
		m_stack -> getcards() -> newcontrol(p_control, False);
	}

	static std::vector<std::string> split(const std::string& p_text, char p_by)
	{
		std::vector<std::string> t_parts;
		std::istringstream t_stream(p_text);
		std::string t_part;
		while(std::getline(t_stream, t_part, p_by))
		{
			size_t t_start = t_part . find_first_not_of(' ');
			if (t_start != std::string::npos)
				t_parts . push_back(t_part . substr(t_start, t_part . find_last_not_of(' ') - t_start + 1));
		}
		return t_parts;
	}

	// Draws a button of 80 by 24 points, or of the size that it is given, whose left top is at 10,20.
	// What it is like is a list with ";" between: properties, as "style: check", and what the mouse
	// and the keys make of it, as "armed"
	std::string drawn_with(const std::string& p_look, const std::string& p_like)
	{
		TestTheme t_theme;
		bool t_themed = p_look . rfind("theme", 0) == 0;
		t_theme . not_drawn = {WTHEME_TYPE_TAB, WTHEME_TYPE_TABPANE};
		if (p_look == "theme" || p_look == "theme of panes")
			t_theme . not_drawn . clear();
		else if (p_look == "theme without buttons")
			t_theme . not_drawn . insert({WTHEME_TYPE_PUSHBUTTON, WTHEME_TYPE_BEVELBUTTON});
		t_theme . menu_items = p_look == "theme of menus";
		t_theme . metal = p_look == "theme of metal";
		t_theme . metrics = {{WTHEME_METRIC_TABLEFTMARGIN, 4}, {WTHEME_METRIC_TABRIGHTMARGIN, 6}, {WTHEME_METRIC_TABOVERLAP, 1}, {WTHEME_METRIC_TABSTARTOFFSET, 3}, {WTHEME_METRIC_TABNONSELECTEDOFFSET, 2}, {WTHEME_METRIC_OPTIONBUTTONARROWSIZE, 15}};
		t_theme . properties = {WTHEME_PROP_SUPPORTHOVERING};
		if (p_look == "theme of panes")
		{
			t_theme . metrics[WTHEME_METRIC_TABBUTTON_HEIGHT] = 30;
			t_theme . properties . insert({WTHEME_PROP_TABSELECTONMOUSEUP, WTHEME_PROP_DRAWTABPANEFIRST, WTHEME_PROP_TABBUTTONSOVERLAPPANE});
		}
		OXTThemeSetCurrent(t_themed ? &t_theme : nil, p_look == "Motif" ? LF_MOTIF : p_look == "Mac" ? LF_MAC : LF_WIN95);
		std::string t_drawing = drawn(p_like);
		OXTThemeSetCurrent(nil, LF_MOTIF);
		return t_drawing;
	}

	std::string drawn(const std::string& p_like, bool p_every_call = false)
	{
		OXTMessagesLocked t_locked;
		TestButton *t_button = new TestButton;
		std::string t_label;
		uint4 t_state = 0;
		bool t_isolated = false, t_sprite = false, t_hovering = false, t_clicked = false;
		int t_menu_item = MENUCONTROL_NONE;
		add(t_button, 1002, OXTRectangleMake(10, 20, 80, 24));
		for(const auto& t_part : split(p_like, ';'))
		{
			size_t t_colon = t_part . find(':');
			if (t_colon != std::string::npos)
			{
				std::string t_value = t_part . substr(t_part . size() > t_colon + 1 ? t_colon + 2 : t_colon + 1);
				for(size_t t_at; (t_at = t_value . find('/')) != std::string::npos;)
					t_value[t_at] = '\n';
				set(t_button, t_part . substr(0, t_colon), t_value);
			}
			else if (t_part == "armed")
				t_state |= CS_ARMED;
			else if (t_part == "focused")
				t_state |= CS_KFOCUSED;
			else if (t_part == "pressed")
				t_state |= CS_MFOCUSED;
			else if (t_part == "default")
				t_state |= CS_SHOW_DEFAULT;
			else if (t_part == "with its menu")
				t_state |= CS_SUBMENU;
			else if (t_part == "menu item")
				t_menu_item = MENUCONTROL_ITEM;
			else if (t_part == "menu separator")
				t_menu_item = MENUCONTROL_SEPARATOR;
			else if (t_part == "under the mouse")
				t_hovering = true;
			else if (t_part == "clicked")
				t_clicked = true;
			else if (t_part == "in the menu bar")
				t_button -> setparent(m_menu_bar);
			else if (t_part == "with a shadow behind it")
				cast_shadow(t_button);
			else if (t_part == "isolated")
				t_isolated = true;
			else if (t_part == "sprite")
				t_sprite = true;
			else
				ADD_FAILURE() << t_part;
		}
		t_button -> open();
		t_button -> use_font(m_font);
		// (25 points from its left, and 8 from its top)
		if ((t_hovering || t_clicked) && t_button -> getentry() == nil)
			t_button -> mfocus(t_button -> getrect() . x + 25, t_button -> getrect() . y + 8);
		if (t_clicked && t_button -> getentry() == nil)
			t_button -> mdown(Button1);
		t_button -> setstate(True, t_state);
		t_button -> setmenucontrol(t_menu_item);

		RecordedDrawing t_drawing(OXTRectangleMake(0, 0, 400, 300));
		t_drawing . every_call = p_every_call;
		name_colours(t_drawing);
		uint4 t_alignment = t_button -> getflags() & F_ALIGNMENT;
		if (!p_every_call)
			t_drawing . place = [&](const std::string& p_text, double p_x, double p_y, OXTFontRef p_font)
			{
				// (the keys of a menu item are at its right, by their width in whole points, and the name
				// of a button is at the left of the label)
				if (p_text == "\"Ctrl+K\"")
					return place(F_ALIGN_RIGHT, p_text, p_x, p_y, p_font, true);
				return place(p_text == "\"Nr 1\"" ? F_ALIGN_LEFT : t_alignment, p_text, p_x, p_y, p_font);
			};
		t_button -> draw(&t_drawing, OXTRectangleMake(0, 0, 400, 300), t_isolated, t_sprite);
		EXPECT_TRUE(t_drawing . complete()) << p_like;

		t_button -> close();
		m_stack -> getcards() -> removecontrol(t_button, False, True);
		m_stack -> removecontrol(t_button);
		remove(t_button);

		std::string t_text;
		for(const auto& t_line : t_drawing . lines)
			t_text += t_line + "\n";
		return t_text;
	}

	static void name_colours(RecordedDrawing& x_drawing)
	{
		for(const auto& t_colour : k_colours)
			x_drawing . colours . push_back({t_colour . property, colour_of(t_colour . red, t_colour . green, t_colour . blue)});
		x_drawing . colours . push_back({"black", {0, 0, 0}});
		x_drawing . colours . push_back({"white", {0xffff, 0xffff, 0xffff}});
		x_drawing . colours . push_back({"gray", x_drawing . getgray()});
	}

	// The colour that the system gives the back of a control of that kind, as a drawing says it, and
	// white where it has none. (A Mac has one for each, and not the same in every version of macOS)
	static std::string system_colour(OXTPlatformControlType p_control)
	{
		OXTColor t_colour;
		if (!OXTPlatformGetControlThemePropColor(p_control, kOXTPlatformControlPartNone, kOXTPlatformControlStateNormal, kOXTPlatformThemePropertyBackgroundColor, t_colour))
			return "white";
		RecordedDrawing t_drawing(OXTRectangleMake(0, 0, 1, 1));
		name_colours(t_drawing);
		return t_drawing . colour(t_colour);
	}

	// What a drawing should be, where it has the colours that the system gives a menu or a field
	static std::string with_system_colours(std::string p_drawing)
	{
		const std::pair<std::string, OXTPlatformControlType> k_kinds[] = {{"menuColor", kOXTPlatformControlTypeOptionMenu}, {"fieldColor", kOXTPlatformControlTypeInputField}};
		for(const auto& t_kind : k_kinds)
		{
			std::string t_colour = system_colour(t_kind . second);
			for(size_t t_at; (t_at = p_drawing . find(t_kind . first)) != std::string::npos;)
				p_drawing . replace(t_at, t_kind . first . size(), t_colour);
		}
		return p_drawing;
	}

	int width(const std::string& p_text)
	{
		OXTAutoStringRef t_string;
		/* UNCHECKED */ OXTStringCreateWithCString(p_text . c_str(), &t_string);
		return OXTFontMeasureText(m_font, *t_string, OXTGAffineTransformMakeIdentity());
	}

	// Words are not as wide with one font as with another: where they are in the middle, that is
	// where their middle is, and where they are on the right it is where they end
	static std::string place(uint4 p_alignment, const std::string& p_text, double p_x, double p_y, OXTFontRef p_font, bool p_whole_points = false)
	{
#if defined(_MACOSX)
		// (A Mac has the label of a button two points higher, and the tabs, which have no words
		// here, as they are everywhere)
		if (p_text . size() > 2)
			p_y += 2;
#endif
		OXTAutoStringRef t_string;
		/* UNCHECKED */ OXTStringCreateWithBytes((const byte_t *)p_text . data() + 1, p_text . size() - 2, kOXTStringEncodingUTF8, false, &t_string);
		double t_width = OXTFontMeasureTextFloat(p_font, *t_string, OXTGAffineTransformMakeIdentity());
		if (p_whole_points)
			t_width = std::floor(t_width);
		if (p_alignment == F_ALIGN_CENTER)
			return "around " + RecordedDrawing::numbers({std::ceil(p_x + t_width / 2 - 1.0 / 1024), p_y});
		if (p_alignment == F_ALIGN_RIGHT)
			return "up to " + RecordedDrawing::numbers({std::ceil(p_x + t_width - 1.0 / 1024), p_y});
		return "at " + RecordedDrawing::numbers({p_x, p_y});
	}

	OXTStack *m_stack = nil;
	OXTGroup *m_menu_bar = nil;
	OXTFontRef m_system_font = nil;
	OXTFontStruct m_metrics;
	OXTFontRef m_font = nil;
};

} // namespace

// What each button draws, in one look or in more. The fourth text is what it draws on a Mac, where
// that is something else. (menuColor and fieldColor are those of system_colour above)
static const struct { const char *look; const char *like; const char *drawing; const char *on_a_mac; } k_drawings[] =
{
	{"Motif", "label: OK", R"(
fill 12,22,88,42: backColor
fill polygon 10,20 90,20 90,22 12,22 12,44 10,44: topColor
fill polygon 90,44 10,44 12,42 88,42 88,22 90,20: bottomColor
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows", "label: OK", R"(
fill 12,22,88,42: backColor
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Mac", "label: OK", R"(
fill 11,21,89,43: backColor
lines 12,20 87,20 89,22 89,41 87,43 12,43 10,41 10,22 12,20: black
lines 11,41 86,41 86,40 87,40 87,21: bottomColor
lines 12,41 12,22 13,23 12,22 87,22: topColor
lines 12,42 87,42 87,41 88,41 88,22: #707070707070
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Motif", "label: OK; hilite: true", R"(
fill 12,22,88,42: hiliteColor
fill polygon 10,20 90,20 90,22 12,22 12,44 10,44: bottomColor
fill polygon 90,44 10,44 12,42 88,42 88,22 90,20: topColor
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows", "label: OK; hilite: true", R"(
fill 12,22,88,42: backColor
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: black
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: bottomColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: backColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: topColor
text "OK" around 51,37 in 10,20,90,44: foreColor
)", nullptr},
	{"Mac", "label: OK; hilite: true", R"(
fill 11,21,89,43: gray
lines 12,20 87,20 89,22 89,41 87,43 12,43 10,41 10,22 12,20: black
lines 11,41 86,41 86,40 87,40 87,21: #707070707070
lines 12,42 87,42 87,41 88,41 88,22: bottomColor
text "OK" around 50,36 in 10,20,90,44: backColor
)", R"(
fill 11,21,89,43: gray
lines 12,20 87,20 89,22 89,41 87,43 12,43 10,41 10,22 12,20: black
lines 11,41 86,41 86,40 87,40 87,21: #707070707070
lines 12,42 87,42 87,41 88,41 88,22: bottomColor
text "OK" around 50,36 in 10,20,90,44: foreColor
)"},
	{"Motif", "label: OK; disabled: true", R"(
fill 12,22,88,42: backColor
fill polygon 10,20 90,20 90,22 12,22 12,44 10,44: topColor
fill polygon 90,44 10,44 12,42 88,42 88,22 90,20: bottomColor
layer, opacity 127
text "OK" around 50,36 in 10,20,90,44: gray
end of the layer
)", nullptr},
	{"Windows", "label: OK; disabled: true", R"(
fill 12,22,88,42: backColor
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "OK" around 51,37 in 10,20,90,44: topColor
text "OK" around 50,36 in 10,20,90,44: bottomColor
)", nullptr},
	{"Mac", "label: OK; disabled: true", R"(
fill 11,21,89,43: backColor
lines 12,20 87,20 89,22 89,41 87,43 12,43 10,41 10,22 12,20: gray
text "OK" around 50,36 in 10,20,90,44: gray
)", nullptr},
	{"Motif", "label: OK; default", R"(
fill 12,22,88,42: backColor
fill polygon 6,16 94,16 94,17 7,17 7,48 6,48: bottomColor
fill polygon 94,48 6,48 7,47 93,47 93,17 94,16: topColor
rect 6,16,94,48 inside: borderColor, 1 wide, ends 1,1
fill polygon 10,20 90,20 90,22 12,22 12,44 10,44: topColor
fill polygon 90,44 10,44 12,42 88,42 88,22 90,20: bottomColor
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows", "label: OK; default", R"(
fill 12,22,88,42: backColor
rect 9,19,91,45 inside: borderColor, 1 wide, ends 1,1
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Mac", "label: OK; default", R"(
fill 11,21,89,43: backColor
lines 10,17 89,17 92,20 92,43 89,46 10,46 7,43 7,20 10,17: black
lines 11,19 88,19 88,20 89,20 89,21 90,20 90,43 89,42 89,43 88,43 89,44 9,44 11,43 10,43 10,42 9,43 9,21 10,21 10,20 11,20: bottomColor
lines 10,45 89,45 91,43 91,20: #707070707070
lines 12,20 87,20 89,22 89,41 87,43 12,43 10,41 10,22 12,20: black
lines 11,41 86,41 86,40 87,40 87,21: bottomColor
lines 12,41 12,22 13,23 12,22 87,22: topColor
lines 12,42 87,42 87,41 88,41 88,22: #707070707070
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Motif", "label: OK; focused", R"(
rect 8,18,92,46 inside: borderColor, 2 wide, ends 1,1
fill 12,22,88,42: backColor
fill polygon 10,20 90,20 90,22 12,22 12,44 10,44: topColor
fill polygon 90,44 10,44 12,42 88,42 88,22 90,20: bottomColor
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows", "label: OK; focused", R"(
fill 12,22,88,42: backColor
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "OK" around 50,36 in 10,20,90,44: foreColor
rect 13,23,86,40: black, ink 10, 1 wide, dashes 0,1,1
)", R"(
fill 12,22,88,42: backColor
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "OK" around 50,36 in 10,20,90,44: foreColor
fill 13,23,87,24: backColor opaque dots at 0,0 on black
fill 13,40,87,41: backColor opaque dots at 0,0 on black
fill 13,23,14,41: backColor opaque dots at 0,0 on black
fill 86,23,87,41: backColor opaque dots at 0,0 on black
)"},
	{"Mac", "label: OK; focused", R"(
fill 11,21,89,43: backColor
lines 12,20 87,20 89,22 89,41 87,43 12,43 10,41 10,22 12,20: black
lines 11,41 86,41 86,40 87,40 87,21: bottomColor
lines 12,41 12,22 13,23 12,22 87,22: topColor
lines 12,42 87,42 87,41 88,41 88,22: #707070707070
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Motif", "label: OK; armed", R"(
fill 12,22,88,42: backColor
fill polygon 10,20 90,20 90,22 12,22 12,44 10,44: topColor
fill polygon 90,44 10,44 12,42 88,42 88,22 90,20: bottomColor
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows", "label: OK; armed", R"(
fill 12,22,88,42: backColor
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Mac", "label: OK; armed", R"(
fill 11,21,89,43: backColor
lines 12,20 87,20 89,22 89,41 87,43 12,43 10,41 10,22 12,20: black
lines 11,41 86,41 86,40 87,40 87,21: bottomColor
lines 12,41 12,22 13,23 12,22 87,22: topColor
lines 12,42 87,42 87,41 88,41 88,22: #707070707070
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Motif, Windows, Mac", "label: OK; threeD: false; hilite: true", R"(
fill 12,22,88,42: hiliteColor
rect 10,20,90,44 inside: borderColor, 2 wide, ends 1,1
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Motif", "style: transparent; label: OK; hilite: true", R"(
fill polygon 10,20 90,20 90,22 12,22 12,44 10,44: topColor
fill polygon 90,44 10,44 12,42 88,42 88,22 90,20: bottomColor
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows", "style: transparent; label: OK; hilite: true", R"(
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "OK" around 51,37 in 10,20,90,44: foreColor
)", nullptr},
	{"Mac", "style: transparent; label: OK; hilite: true", R"(
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Motif", "style: opaque; label: OK; hilite: true", R"(
fill 10,20,90,44: hiliteColor
fill polygon 10,20 90,20 90,22 12,22 12,44 10,44: topColor
fill polygon 90,44 10,44 12,42 88,42 88,22 90,20: bottomColor
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows", "style: opaque; label: OK; hilite: true", R"(
fill 10,20,90,44: backColor
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "OK" around 51,37 in 10,20,90,44: foreColor
)", nullptr},
	{"Mac", "style: opaque; label: OK; hilite: true", R"(
fill 10,20,90,44: hiliteColor
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Motif", "style: shadow; label: OK", R"(
fill 12,22,84,38: backColor
fill 14,40,90,44: shadowColor
fill 86,24,90,44: shadowColor
fill polygon 10,20 86,20 86,22 12,22 12,40 10,40: topColor
fill polygon 86,40 10,40 12,38 84,38 84,22 86,20: bottomColor
text "OK" around 48,34 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows, Mac", "style: shadow; label: OK", R"(
fill 12,22,84,38: backColor
fill 14,40,90,44: shadowColor
fill 86,24,90,44: shadowColor
fill polygon 11,21 86,21 86,22 12,22 12,40 11,40: topColor
fill polygon 12,22 85,22 85,23 13,23 13,39 12,39: backColor
fill polygon 85,39 11,39 12,38 84,38 84,22 85,21: bottomColor
fill polygon 86,40 10,40 11,39 85,39 85,21 86,20: black
text "OK" around 48,34 in 10,20,90,44: foreColor
)", nullptr},
	{"Motif, Windows, Mac", "style: roundRect; label: OK; hilite: true", R"(
fill round rect 11,21,89,43, 15 round: hiliteColor
round rect 10,20,90,44, 15 round inside: foreColor, 1 wide
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Motif, Windows, Mac", "style: oval; label: OK; showBorder: true; opaque: true", R"(
fill arc 12,22,88,42: backColor
arc 10,20,90,44: foreColor
text "OK" at 14,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Motif", "style: rectangle; label: OK; hilite: true", R"(
fill 12,22,88,42: hiliteColor
fill polygon 10,20 90,20 90,22 12,22 12,44 10,44: bottomColor
fill polygon 90,44 10,44 12,42 88,42 88,22 90,20: topColor
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows, Mac", "style: rectangle; label: OK; hilite: true", R"(
fill 12,22,88,42: hiliteColor
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: black
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: bottomColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: backColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: topColor
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Motif", "style: checkbox; label: OK", R"(
text "OK" at 31,36 in 10,20,90,44: foreColor
fill polygon 14,25 27,25 27,27 16,27 16,38 14,38: topColor
fill polygon 27,38 14,38 16,36 25,36 25,27 27,25: bottomColor
fill 16,27,25,36: backColor
)", nullptr},
	{"Windows", "style: checkbox; label: OK", R"(
text "OK" at 30,37 in 10,20,90,44: foreColor
fill polygon 13,27 25,27 25,28 14,28 14,39 13,39: bottomColor
fill polygon 14,28 24,28 24,29 15,29 15,38 14,38: black
fill polygon 24,38 13,38 14,37 23,37 23,28 24,27: backColor
fill polygon 25,39 12,39 13,38 24,38 24,27 25,26: topColor
fill 14,28,23,37: white
)", nullptr},
	{"Mac", "style: checkbox; label: OK", R"(
text "OK" at 31,36 in 10,20,90,44: foreColor
fill 13,27,23,37: backColor
fill polygon 13,27 23,27 23,28 14,28 14,37 13,37: topColor
fill polygon 23,37 13,37 14,36 22,36 22,28 23,27: bottomColor
rect 12,26,24,38: black
)", nullptr},
	{"Motif", "style: checkbox; label: OK; hilite: true", R"(
fill polygon 10,20 90,20 90,22 12,22 12,44 10,44: topColor
fill polygon 90,44 10,44 12,42 88,42 88,22 90,20: bottomColor
text "OK" at 31,36 in 10,20,90,44: foreColor
fill polygon 14,25 27,25 27,27 16,27 16,38 14,38: bottomColor
fill polygon 27,38 14,38 16,36 25,36 25,27 27,25: topColor
fill 16,27,25,36: hiliteColor
)", nullptr},
	{"Windows", "style: checkbox; label: OK; hilite: true", R"(
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "OK" at 30,37 in 10,20,90,44: foreColor
fill polygon 13,27 25,27 25,28 14,28 14,39 13,39: bottomColor
fill polygon 14,28 24,28 24,29 15,29 15,38 14,38: black
fill polygon 24,38 13,38 14,37 23,37 23,28 24,27: backColor
fill polygon 25,39 12,39 13,38 24,38 24,27 25,26: topColor
fill 14,28,23,37: white
fill polygon 15,31 17,33 22,28 22,31 17,36 15,34: black
)", nullptr},
	{"Mac", "style: checkbox; label: OK; hilite: true", R"(
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "OK" at 31,36 in 10,20,90,44: foreColor
fill 13,27,23,37: backColor
fill polygon 13,27 23,27 23,28 14,28 14,37 13,37: topColor
fill polygon 23,37 13,37 14,36 22,36 22,28 23,27: bottomColor
lines 14,31 17,34 24,27 23,27 17,33 15,31: black
lines 15,33 17,35 18,35 25,28: shadowColor
lines 17,35 24,28: #707070707070
rect 12,26,24,38: black
)", nullptr},
	{"Motif", "style: checkbox; label: OK; hilite: true; disabled: true", R"(
fill polygon 10,20 90,20 90,22 12,22 12,44 10,44: topColor
fill polygon 90,44 10,44 12,42 88,42 88,22 90,20: bottomColor
layer, opacity 127
text "OK" at 31,36 in 10,20,90,44: gray
end of the layer
fill polygon 14,25 27,25 27,27 16,27 16,38 14,38: bottomColor, opacity 127
fill polygon 27,38 14,38 16,36 25,36 25,27 27,25: topColor, opacity 127
fill 16,27,25,36: hiliteColor, opacity 127
)", nullptr},
	{"Windows", "style: checkbox; label: OK; hilite: true; disabled: true", R"(
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "OK" at 31,38 in 10,20,90,44: topColor
text "OK" at 30,37 in 10,20,90,44: bottomColor
fill polygon 13,27 25,27 25,28 14,28 14,39 13,39: bottomColor
fill polygon 14,28 24,28 24,29 15,29 15,38 14,38: black
fill polygon 24,38 13,38 14,37 23,37 23,28 24,27: backColor
fill polygon 25,39 12,39 13,38 24,38 24,27 25,26: topColor
fill polygon 15,31 17,33 22,28 22,31 17,36 15,34: black
)", nullptr},
	{"Mac", "style: checkbox; label: OK; hilite: true; disabled: true", R"(
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "OK" at 31,36 in 10,20,90,44: gray
rect 13,27,23,37: gray
)", nullptr},
	{"Motif", "style: radioButton; label: OK", R"(
text "OK" at 31,36 in 10,20,90,44: foreColor
fill polygon 14,31 20,26 26,31 20,37: backColor
fill polygon 14,31 20,26 26,31 23,31 20,29 17,31: topColor
fill polygon 26,31 20,37 14,31 17,31 20,34 23,31: bottomColor
)", nullptr},
	{"Windows", "style: radioButton; label: OK", R"(
text "OK" at 30,37 in 10,20,90,44: foreColor
lines 14,35 14,34 13,33 13,30 14,29 14,28 15,27 16,27 17,26 20,26 21,27 22,27: bottomColor
lines 15,36 16,36 17,37 20,37 21,36 22,36 23,35 23,34 24,33 24,30 23,29 23,28: topColor
lines 15,34 14,33 14,30 15,29 15,28 16,28 17,27 20,27 21,28 22,28: black
fill polygon 15,33 15,30 17,28 20,28 22,30 22,33 20,35 17,35 15,33: white
lines 15,33 15,30 17,28 20,28 22,30 22,33 20,35 17,35 15,33: white
)", nullptr},
	{"Mac", "style: radioButton; label: OK", R"(
text "OK" at 31,36 in 10,20,90,44: foreColor
picture 10,24,26,40
)", nullptr},
	{"Motif", "style: radioButton; label: OK; hilite: true", R"(
fill polygon 10,20 90,20 90,22 12,22 12,44 10,44: topColor
fill polygon 90,44 10,44 12,42 88,42 88,22 90,20: bottomColor
text "OK" at 31,36 in 10,20,90,44: foreColor
fill polygon 14,31 20,26 26,31 20,37: hiliteColor
fill polygon 14,31 20,26 26,31 23,31 20,29 17,31: bottomColor
fill polygon 26,31 20,37 14,31 17,31 20,34 23,31: topColor
)", nullptr},
	{"Windows", "style: radioButton; label: OK; hilite: true", R"(
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "OK" at 30,37 in 10,20,90,44: foreColor
lines 14,35 14,34 13,33 13,30 14,29 14,28 15,27 16,27 17,26 20,26 21,27 22,27: bottomColor
lines 15,36 16,36 17,37 20,37 21,36 22,36 23,35 23,34 24,33 24,30 23,29 23,28: topColor
lines 15,34 14,33 14,30 15,29 15,28 16,28 17,27 20,27 21,28 22,28: black
fill polygon 15,33 15,30 17,28 20,28 22,30 22,33 20,35 17,35 15,33: white
lines 15,33 15,30 17,28 20,28 22,30 22,33 20,35 17,35 15,33: white
fill 17,31,21,33: black
fill 18,30,20,34: black
)", nullptr},
	{"Mac", "style: radioButton; label: OK; hilite: true", R"(
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "OK" at 31,36 in 10,20,90,44: foreColor
picture 10,24,26,40
)", nullptr},
	{"Motif", "style: menu; menuMode: pulldown; label: File", R"(
fill 12,22,88,42: backColor
fill polygon 10,20 90,20 90,22 12,22 12,44 10,44: topColor
fill polygon 90,44 10,44 12,42 88,42 88,22 90,20: bottomColor
text "File" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows, Mac", "style: menu; menuMode: pulldown; label: File", R"(
fill 12,22,88,42: backColor
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "File" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Motif", "style: menu; menuMode: pulldown; label: File; showBorder: false; armed; in the menu bar", R"(
fill 10,20,90,44: backColor
fill polygon 10,20 90,20 90,22 12,22 12,44 10,44: topColor
fill polygon 90,44 10,44 12,42 88,42 88,22 90,20: bottomColor
text "File" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows, Mac", "style: menu; menuMode: pulldown; label: File; showBorder: false; armed; in the menu bar", R"(
fill 10,20,90,44: hiliteColor
text "File" around 50,36 in 10,20,90,44: backColor
)", nullptr},
	{"Motif", "style: menu; menuMode: option; label: one", R"(
fill 12,22,88,42: backColor
fill polygon 72,28 84,28 84,30 74,30 74,36 72,36: topColor
fill polygon 84,36 72,36 74,34 82,34 82,30 84,28: bottomColor
fill polygon 10,20 90,20 90,22 12,22 12,44 10,44: topColor
fill polygon 90,44 10,44 12,42 88,42 88,22 90,20: bottomColor
text "one" around 40,36 in 10,20,63,44: foreColor
)", nullptr},
	{"Windows", "style: menu; menuMode: option; label: one", R"(
fill 12,22,88,42: menuColor
fill 68,22,88,42: backColor
fill polygon 73,29 81,29 77,33 77,33 73,29: black
lines 73,29 81,29 77,33 77,33 73,29: black
fill polygon 69,23 88,23 88,24 70,24 70,42 69,42: gray
fill polygon 70,24 87,24 87,25 71,25 71,41 70,41: topColor
fill polygon 87,41 69,41 70,40 86,40 86,24 87,23: bottomColor
fill polygon 88,42 68,42 69,41 87,41 87,23 88,22: black
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: bottomColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: black
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: backColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: topColor
text "one" around 38,36 in 14,20,66,44: foreColor
)", nullptr},
	{"Mac", "style: menu; menuMode: option; label: one", R"(
fill 12,22,88,42: backColor
fill polygon 11,21 67,21 67,22 12,22 12,43 11,43: topColor
fill polygon 67,43 11,43 12,42 66,42 66,22 67,21: bottomColor
lines 12,20 87,20 89,22 89,41 87,43 12,43 10,41 10,22 12,20: black
fill polygon 68,22 88,22 88,23 69,23 69,42 68,42: topColor
fill polygon 88,42 68,42 69,41 87,41 87,23 88,22: bottomColor
lines 68,42 87,42 87,41 88,41 88,22: #707070707070
fill polygon 74,30 81,30 78,27 77,27 74,30: black
lines 74,30 81,30 78,27 77,27 74,30: black
fill polygon 74,34 81,34 78,37 77,37 74,34: black
lines 74,34 81,34 78,37 77,37 74,34: black
text "one" around 38,36 in 10,20,66,44: foreColor
)", nullptr},
	{"Motif", "style: menu; menuMode: option; label: one; focused", R"(
rect 8,18,92,46 inside: borderColor, 2 wide, ends 1,1
fill 12,22,88,42: backColor
fill polygon 72,28 84,28 84,30 74,30 74,36 72,36: topColor
fill polygon 84,36 72,36 74,34 82,34 82,30 84,28: bottomColor
fill polygon 10,20 90,20 90,22 12,22 12,44 10,44: topColor
fill polygon 90,44 10,44 12,42 88,42 88,22 90,20: bottomColor
text "one" around 40,36 in 10,20,63,44: foreColor
)", nullptr},
	{"Windows", "style: menu; menuMode: option; label: one; focused", R"(
fill 12,22,88,42: hiliteColor
fill 68,22,88,42: backColor
fill polygon 73,29 81,29 77,33 77,33 73,29: black
lines 73,29 81,29 77,33 77,33 73,29: black
fill polygon 69,23 88,23 88,24 70,24 70,42 69,42: gray
fill polygon 70,24 87,24 87,25 71,25 71,41 70,41: topColor
fill polygon 87,41 69,41 70,40 86,40 86,24 87,23: bottomColor
fill polygon 88,42 68,42 69,41 87,41 87,23 88,22: black
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: bottomColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: black
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: backColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: topColor
text "one" around 38,36 in 14,20,66,44: backColor
)", nullptr},
	{"Mac", "style: menu; menuMode: option; label: one; focused", R"(
fill 12,22,88,42: backColor
fill polygon 11,21 67,21 67,22 12,22 12,43 11,43: topColor
fill polygon 67,43 11,43 12,42 66,42 66,22 67,21: bottomColor
lines 12,20 87,20 89,22 89,41 87,43 12,43 10,41 10,22 12,20: black
fill polygon 68,22 88,22 88,23 69,23 69,42 68,42: topColor
fill polygon 88,42 68,42 69,41 87,41 87,23 88,22: bottomColor
lines 68,42 87,42 87,41 88,41 88,22: #707070707070
fill polygon 74,30 81,30 78,27 77,27 74,30: black
lines 74,30 81,30 78,27 77,27 74,30: black
fill polygon 74,34 81,34 78,37 77,37 74,34: black
lines 74,34 81,34 78,37 77,37 74,34: black
text "one" around 38,36 in 10,20,66,44: foreColor
)", nullptr},
	{"Motif", "style: menu; menuMode: comboBox; label: ", R"(
fill 66,20,90,44: backColor
fill polygon 75,38 69,26 81,26: backColor
line 75,38 81,26: bottomColor
lines 75,38 69,26 81,26: topColor
line 75,37 80,27: bottomColor
lines 75,37 70,27 80,27: topColor
fill 68,25,82,39: backColor
fill polygon 71,30 76,30 74,32 73,32 71,30: black
lines 71,30 76,30 74,32 73,32 71,30: black
fill polygon 68,25 82,25 82,27 70,27 70,39 68,39: topColor
fill polygon 82,39 68,39 70,37 80,37 80,27 82,25: bottomColor
fill polygon 10,20 90,20 90,22 12,22 12,44 10,44: bottomColor
fill polygon 90,44 10,44 12,42 88,42 88,22 90,20: topColor
fill 12,22,68,42: backColor
text "" around 18,37 with breaks in 12,22,68,42: foreColor
)", nullptr},
	{"Windows", "style: menu; menuMode: comboBox; label: ", R"(
fill 68,22,88,42: backColor
fill polygon 73,29 81,29 77,33 77,33 73,29: black
lines 73,29 81,29 77,33 77,33 73,29: black
fill polygon 69,23 88,23 88,24 70,24 70,42 69,42: gray
fill polygon 70,24 87,24 87,25 71,25 71,41 70,41: topColor
fill polygon 87,41 69,41 70,40 86,40 86,24 87,23: bottomColor
fill polygon 88,42 68,42 69,41 87,41 87,23 88,22: black
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: bottomColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: black
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: backColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: topColor
fill 12,22,68,42: fieldColor
text "" around 14,36 with breaks in 12,22,68,42: foreColor
)", nullptr},
	{"Mac", "style: menu; menuMode: comboBox; label: ", R"(
rect 10,20,64,44 inside: borderColor, 1 wide, ends 1,1
fill 66,20,90,44: backColor
lines 68,20 87,20 89,22 89,41 87,43 68,43 66,41 66,22 68,20: black
fill polygon 68,22 88,22 88,23 69,23 69,42 68,42: topColor
fill polygon 88,42 68,42 69,41 87,41 87,23 88,22: bottomColor
lines 68,42 87,42 87,41 88,41 88,22: #707070707070
fill polygon 74,30 81,30 78,27 77,27 74,30: black
lines 74,30 81,30 78,27 77,27 74,30: black
fill polygon 74,34 81,34 78,37 77,37 74,34: black
lines 74,34 81,34 78,37 77,37 74,34: black
fill 12,22,63,42: fieldColor
text "" around 18,37 with breaks in 12,22,63,42: foreColor
)", nullptr},
	{"Motif", "style: menu; menuMode: cascade; label: More; showBorder: false; autoArm: true; menu item; textAlign: left", R"(
fill 10,20,90,44: backColor
text "More" at 14,36 in 10,20,90,44: foreColor
lines 83,32 74,28 74,36: topColor
line 83,32 74,36: bottomColor
lines 84,32 73,27 73,37: topColor
line 84,32 73,37: bottomColor
)", nullptr},
	{"Windows, Mac", "style: menu; menuMode: cascade; label: More; showBorder: false; autoArm: true; menu item; textAlign: left", R"(
fill 10,20,90,44: backColor
text "More" at 14,36 in 10,20,90,44: foreColor
fill polygon 81,32 77,36 77,28: black
)", R"(
fill 10,20,90,44: backColor
text "More" at 14,36 in 10,20,90,44: foreColor
fill polygon 81,32 77,36 77,28: foreColor
)"},
	{"Motif", "style: menu; menuMode: cascade; label: More; showBorder: false; autoArm: true; menu item; textAlign: left; armed", R"(
fill 10,20,90,44: backColor
fill polygon 10,20 90,20 90,22 12,22 12,44 10,44: topColor
fill polygon 90,44 10,44 12,42 88,42 88,22 90,20: bottomColor
text "More" at 14,36 in 10,20,90,44: foreColor
fill polygon 83,32 74,28 74,36: hiliteColor
lines 83,32 74,28 74,36: bottomColor
line 83,32 74,36: topColor
lines 84,32 73,27 73,37: bottomColor
line 84,32 73,37: topColor
)", nullptr},
	{"Windows, Mac", "style: menu; menuMode: cascade; label: More; showBorder: false; autoArm: true; menu item; textAlign: left; armed", R"(
fill 10,20,90,44: hiliteColor
text "More" at 14,36 in 10,20,90,44: backColor
fill polygon 81,32 77,36 77,28: black
)", R"(
fill 10,20,90,44: hiliteColor
text "More" at 14,36 in 10,20,90,44: backColor
fill polygon 81,32 77,36 77,28: backColor
)"},
	{"Motif", "style: menu; menuMode: cascade; label: More; showBorder: false; autoArm: true; menu item; textAlign: left; disabled: true", R"(
fill 10,20,90,44: backColor
layer, opacity 127
text "More" at 14,36 in 10,20,90,44: gray
lines 83,32 74,28 74,36: topColor
line 83,32 74,36: bottomColor
lines 84,32 73,27 73,37: topColor
line 84,32 73,37: bottomColor
end of the layer
)", nullptr},
	{"Windows", "style: menu; menuMode: cascade; label: More; showBorder: false; autoArm: true; menu item; textAlign: left; disabled: true", R"(
fill 10,20,90,44: backColor
text "More" at 15,37 in 10,20,90,44: topColor
fill polygon 82,33 78,37 78,29: black
text "More" at 14,36 in 10,20,90,44: bottomColor
fill polygon 81,32 77,36 77,28: black
)", R"(
fill 10,20,90,44: backColor
text "More" at 15,37 in 10,20,90,44: topColor
fill polygon 82,33 78,37 78,29: topColor
text "More" at 14,36 in 10,20,90,44: bottomColor
fill polygon 81,32 77,36 77,28: bottomColor
)"},
	{"Mac", "style: menu; menuMode: cascade; label: More; showBorder: false; autoArm: true; menu item; textAlign: left; disabled: true", R"(
fill 10,20,90,44: backColor
text "More" at 14,36 in 10,20,90,44: gray
fill polygon 81,32 77,36 77,28: black
)", R"(
fill 10,20,90,44: backColor
text "More" at 14,36 in 10,20,90,44: gray
fill polygon 81,32 77,36 77,28: gray
)"},
	{"Motif", "menu separator; label: -", R"(
fill 12,22,88,42: backColor
fill polygon 10,20 90,20 90,22 12,22 12,44 10,44: topColor
fill polygon 90,44 10,44 12,42 88,42 88,22 90,20: bottomColor
)", nullptr},
	{"Windows", "menu separator; label: -", R"(
fill 12,22,88,42: backColor
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
)", nullptr},
	{"Mac", "menu separator; label: -", R"(
fill 11,21,89,43: backColor
lines 12,20 87,20 89,22 89,41 87,43 12,43 10,41 10,22 12,20: black
lines 11,41 86,41 86,40 87,40 87,21: bottomColor
lines 12,41 12,22 13,23 12,22 87,22: topColor
lines 12,42 87,42 87,41 88,41 88,22: #707070707070
)", nullptr},
	{"Motif", "style: menu; menuMode: tabbed; rect: 10,20,210,120; text: (///; menuHistory: 2", R"(
fill 12,41,208,118: backColor
fill 15,22,22,35: backColor
lines 14,35 14,24 16,22 23,22: topColor
text "" around 20,36 in 0,0,400,300: foreColor, opacity 127
fill 25,21,41,39: backColor, opacity 127
lines 24,36 24,22 26,20 36,20: topColor, opacity 127
lines 37,22 37,36: bottomColor, opacity 127
lines 37,21 38,22 38,36: black, opacity 127
text "" around 32,34 in 0,0,400,300: foreColor, opacity 127
fill 39,22,46,35: backColor, opacity 127
lines 39,23 40,22 47,22: topColor, opacity 127
lines 48,24 48,35: bottomColor, opacity 127
lines 48,23 49,24 49,35: black, opacity 127
text "" around 44,36 in 0,0,400,300: foreColor, opacity 127
lines 12,118 12,36 24,36: topColor, opacity 127
lines 39,36 208,36: topColor, opacity 127
lines 12,118 208,118 208,37: bottomColor, opacity 127
lines 11,119 209,119 209,37: black, opacity 127
)", nullptr},
	{"Windows", "style: menu; menuMode: tabbed; rect: 10,20,210,120; text: (///; menuHistory: 2", R"(
fill 12,41,208,118: backColor
fill 15,22,22,35: backColor
lines 14,35 14,24 16,22 23,22: topColor
text "" around 20,37 in 0,0,400,300: topColor
text "" around 20,36 in 0,0,400,300: bottomColor
fill 25,21,41,39: backColor
lines 24,36 24,22 26,20 36,20: topColor
lines 37,22 37,36: bottomColor
lines 37,21 38,22 38,36: black
text "" around 32,34 in 0,0,400,300: foreColor
fill 39,22,46,35: backColor
lines 39,23 40,22 47,22: topColor
lines 48,24 48,35: bottomColor
lines 48,23 49,24 49,35: black
text "" around 44,36 in 0,0,400,300: foreColor
lines 12,118 12,36 24,36: topColor
lines 39,36 208,36: topColor
lines 12,118 208,118 208,37: bottomColor
lines 11,119 209,119 209,37: black
)", nullptr},
	{"Mac", "style: menu; menuMode: tabbed; rect: 10,20,210,120; text: (///; menuHistory: 2", R"(
fill 12,41,208,118: backColor
fill polygon 12,36 16,23 18,21 20,20 22,20 24,21 26,23 30,36: shadowColor
lines 12,34 16,23 18,21 20,20 22,20 24,21 26,23 30,34: black
lines 13,34 17,23 18,22 20,21 21,21 23,22 25,23 29,34: bottomColor
lines 14,34 17,25 19,23 20,22 22,22: topColor
text "" around 21,34 in 0,0,400,300: gray
fill polygon 30,36 34,23 36,21 38,20 40,20 42,21 44,23 48,36: backColor
lines 30,34 34,23 36,21 38,20 40,20 42,21 44,23 48,34: black
lines 32,34 35,25 37,23 38,22 40,22: topColor
text "" around 39,34 in 0,0,400,300: foreColor
fill polygon 48,36 52,23 54,21 56,20 58,20 60,21 62,23 66,36: shadowColor
lines 48,34 52,23 54,21 56,20 58,20 60,21 62,23 66,34: black
lines 49,34 53,23 54,22 56,21 57,21 59,22 61,23 65,34: bottomColor
lines 50,34 53,25 55,23 56,22 58,22: topColor
text "" around 57,34 in 0,0,400,300: foreColor
lines 30,34 10,34 10,119 209,119 209,34 48,34: black
lines 31,35 11,35 11,118 208,118 208,35 48,35: bottomColor
lines 31,36 12,36 12,117 207,117 207,36 48,36: topColor
)", nullptr},
	{"Motif", "style: menu; menuMode: tabbed; rect: 10,20,210,120; text: /(//; menuHistory: 1; clicked; pressed", R"(
fill 12,41,208,118: backColor
fill 13,21,29,39: backColor
lines 12,36 12,22 14,20 24,20: topColor
lines 25,22 25,36: bottomColor
lines 25,21 26,22 26,36: black
text "" around 20,34 in 0,0,400,300: foreColor
fill 27,22,34,35: backColor
lines 27,23 28,22 35,22: topColor
lines 36,24 36,35: bottomColor
lines 36,23 37,24 37,35: black
text "" around 32,36 in 0,0,400,300: foreColor, opacity 127
fill 39,22,46,35: backColor, opacity 127
lines 38,35 38,24 40,22 47,22: topColor, opacity 127
lines 48,24 48,35: bottomColor, opacity 127
lines 48,23 49,24 49,35: black, opacity 127
text "" around 44,36 in 0,0,400,300: foreColor, opacity 127
lines 12,118 12,36 12,36: topColor, opacity 127
lines 27,36 208,36: topColor, opacity 127
lines 12,118 208,118 208,37: bottomColor, opacity 127
lines 11,119 209,119 209,37: black, opacity 127
)", nullptr},
	{"Windows", "style: menu; menuMode: tabbed; rect: 10,20,210,120; text: /(//; menuHistory: 1; clicked; pressed", R"(
fill 12,41,208,118: backColor
fill 13,21,29,39: backColor
lines 12,36 12,22 14,20 24,20: topColor
lines 25,22 25,36: bottomColor
lines 25,21 26,22 26,36: black
text "" around 20,34 in 0,0,400,300: foreColor
fill 27,22,34,35: backColor
lines 27,23 28,22 35,22: topColor
lines 36,24 36,35: bottomColor
lines 36,23 37,24 37,35: black
text "" around 32,37 in 0,0,400,300: topColor
text "" around 32,36 in 0,0,400,300: bottomColor
fill 39,22,46,35: backColor
lines 38,35 38,24 40,22 47,22: topColor
lines 48,24 48,35: bottomColor
lines 48,23 49,24 49,35: black
text "" around 44,36 in 0,0,400,300: foreColor
lines 12,118 12,36 12,36: topColor
lines 27,36 208,36: topColor
lines 12,118 208,118 208,37: bottomColor
lines 11,119 209,119 209,37: black
)", nullptr},
	{"Mac", "style: menu; menuMode: tabbed; rect: 10,20,210,120; text: /(//; menuHistory: 1; clicked; pressed", R"(
fill 12,41,208,118: backColor
fill polygon 12,36 16,23 18,21 20,20 22,20 24,21 26,23 30,36: backColor
lines 12,34 16,23 18,21 20,20 22,20 24,21 26,23 30,34: black
lines 14,34 17,25 19,23 20,22 22,22: topColor
text "" around 21,34 in 0,0,400,300: foreColor
fill polygon 30,36 34,23 36,21 38,20 40,20 42,21 44,23 48,36: #707070707070
lines 30,34 34,23 36,21 38,20 40,20 42,21 44,23 48,34: black
lines 31,34 35,23 36,22 38,21 39,21 41,22 43,23 47,34: bottomColor
lines 32,34 35,25 37,23 38,22 40,22: topColor
text "" around 39,34 in 0,0,400,300: gray
fill polygon 48,36 52,23 54,21 56,20 58,20 60,21 62,23 66,36: shadowColor
lines 48,34 52,23 54,21 56,20 58,20 60,21 62,23 66,34: black
lines 49,34 53,23 54,22 56,21 57,21 59,22 61,23 65,34: bottomColor
lines 50,34 53,25 55,23 56,22 58,22: topColor
text "" around 57,34 in 0,0,400,300: foreColor
lines 12,34 10,34 10,119 209,119 209,34 30,34: black
lines 13,35 11,35 11,118 208,118 208,35 30,35: bottomColor
lines 13,36 12,36 12,117 207,117 207,36 30,36: topColor
)", nullptr},
	{"Motif", "style: menu; menuMode: tabbed; rect: 10,20,210,120; text: ///; menuHistory: 3; disabled: true", R"(
fill 12,41,208,118: backColor
fill 15,22,22,35: backColor
lines 14,35 14,24 16,22 23,22: topColor
lines 24,24 24,35: bottomColor
lines 24,23 25,24 25,35: black
text "" around 20,36 in 0,0,400,300: gray, opacity 127
fill 27,22,34,35: backColor, opacity 127
lines 26,35 26,24 28,22 35,22: topColor, opacity 127
text "" around 32,36 in 0,0,400,300: gray, opacity 127
fill 37,21,53,39: backColor, opacity 127
lines 36,36 36,22 38,20 48,20: topColor, opacity 127
lines 49,22 49,36: bottomColor, opacity 127
lines 49,21 50,22 50,36: black, opacity 127
text "" around 44,34 in 0,0,400,300: gray, opacity 127
lines 12,118 12,36 36,36: topColor, opacity 127
lines 51,36 208,36: topColor, opacity 127
lines 12,118 208,118 208,37: bottomColor, opacity 127
lines 11,119 209,119 209,37: black, opacity 127
layer, opacity 127
end of the layer
)", nullptr},
	{"Windows", "style: menu; menuMode: tabbed; rect: 10,20,210,120; text: ///; menuHistory: 3; disabled: true", R"(
fill 12,41,208,118: backColor
fill 15,22,22,35: backColor
lines 14,35 14,24 16,22 23,22: topColor
lines 24,24 24,35: bottomColor
lines 24,23 25,24 25,35: black
text "" around 20,37 in 0,0,400,300: topColor
text "" around 20,36 in 0,0,400,300: bottomColor
fill 27,22,34,35: backColor
lines 26,35 26,24 28,22 35,22: topColor
text "" around 32,37 in 0,0,400,300: topColor
text "" around 32,36 in 0,0,400,300: bottomColor
fill 37,21,53,39: backColor
lines 36,36 36,22 38,20 48,20: topColor
lines 49,22 49,36: bottomColor
lines 49,21 50,22 50,36: black
text "" around 44,35 in 0,0,400,300: topColor
text "" around 44,34 in 0,0,400,300: bottomColor
lines 12,118 12,36 36,36: topColor
lines 51,36 208,36: topColor
lines 12,118 208,118 208,37: bottomColor
lines 11,119 209,119 209,37: black
)", nullptr},
	{"Mac", "style: menu; menuMode: tabbed; rect: 10,20,210,120; text: ///; menuHistory: 3; disabled: true", R"(
fill 12,41,208,118: backColor
fill polygon 12,36 16,23 18,21 20,20 22,20 24,21 26,23 30,36: shadowColor
lines 12,34 16,23 18,21 20,20 22,20 24,21 26,23 30,34: black
lines 13,34 17,23 18,22 20,21 21,21 23,22 25,23 29,34: bottomColor
lines 14,34 17,25 19,23 20,22 22,22: topColor
text "" around 21,34 in 0,0,400,300: gray
fill polygon 30,36 34,23 36,21 38,20 40,20 42,21 44,23 48,36: shadowColor
lines 30,34 34,23 36,21 38,20 40,20 42,21 44,23 48,34: black
lines 31,34 35,23 36,22 38,21 39,21 41,22 43,23 47,34: bottomColor
lines 32,34 35,25 37,23 38,22 40,22: topColor
text "" around 39,34 in 0,0,400,300: gray
fill polygon 48,36 52,23 54,21 56,20 58,20 60,21 62,23 66,36: backColor
lines 48,34 52,23 54,21 56,20 58,20 60,21 62,23 66,34: black
lines 50,34 53,25 55,23 56,22 58,22: topColor
text "" around 57,34 in 0,0,400,300: gray
lines 48,34 10,34 10,119 209,119 209,34 66,34: black
lines 49,35 11,35 11,118 208,118 208,35 66,35: bottomColor
lines 49,36 12,36 12,117 207,117 207,36 66,36: topColor
)", nullptr},
	{"Windows", "label: one/two/three; rect: 10,20,90,80", R"(
fill 12,22,88,78: backColor
fill polygon 11,21 90,21 90,22 12,22 12,80 11,80: topColor
fill polygon 12,22 89,22 89,23 13,23 13,79 12,79: backColor
fill polygon 89,79 11,79 12,78 88,78 88,22 89,21: bottomColor
fill polygon 90,80 10,80 11,79 89,79 89,21 90,20: black
text "one" around 50,38 in 10,20,90,80: foreColor
text "two" around 50,54 in 10,20,90,80: foreColor
text "three" around 50,70 in 10,20,90,80: foreColor
)", nullptr},
	{"Windows", "label: one; textAlign: left", R"(
fill 12,22,88,42: backColor
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "one" at 14,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows", "label: one; textAlign: right; margins: 8", R"(
fill 12,22,88,42: backColor
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "one" up to 82,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows", "label: one; textAlign: left; margins: 1,2,3,4; borderWidth: 4", R"(
fill 14,24,86,40: backColor
fill polygon 10,20 90,20 90,24 14,24 14,44 10,44: topColor
fill polygon 90,44 10,44 14,40 86,40 86,24 90,20: bottomColor
text "one" at 13,35 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows", "label: one; borderWidth: 0", R"(
fill 10,20,90,44: backColor
text "one" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows", "label: one; labelWidth: 30; name: Nr 1", R"(
fill 42,22,88,42: backColor
fill polygon 41,21 90,21 90,22 42,22 42,44 41,44: topColor
fill polygon 42,22 89,22 89,23 43,23 43,43 42,43: backColor
fill polygon 89,43 41,43 42,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 40,44 41,43 89,43 89,21 90,20: black
text "one" around 65,36 in 10,20,90,44: foreColor
text "Nr 1" at 14,36 in 0,0,400,300: foreColor
)", nullptr},
	{"Windows", "label: one; style: shadow; shadowOffset: -4", R"(
fill 16,26,88,42: backColor
fill 10,20,86,24: shadowColor
fill 10,24,14,40: shadowColor
fill polygon 15,25 90,25 90,26 16,26 16,44 15,44: topColor
fill polygon 16,26 89,26 89,27 17,27 17,43 16,43: backColor
fill polygon 89,43 15,43 16,42 88,42 88,26 89,25: bottomColor
fill polygon 90,44 14,44 15,43 89,43 89,25 90,24: black
text "one" around 52,38 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows", "label: one; showName: false", R"(
fill 12,22,88,42: backColor
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
)", nullptr},
	{"Windows", "label: one; acceleratorText: Ctrl+K; textAlign: left", R"(
fill 12,22,88,42: backColor
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "one" at 14,36 in 10,20,90,44: foreColor
text "Ctrl+K" up to 86,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows", "label: one; textAlign: left; showIcon: true; icon: 1001; rect: 10,20,90,80", R"(
fill 12,22,88,78: backColor
fill polygon 11,21 90,21 90,22 12,22 12,80 11,80: topColor
fill polygon 12,22 89,22 89,23 13,23 13,79 12,79: backColor
fill polygon 89,79 11,79 12,78 88,78 88,22 89,21: bottomColor
fill polygon 90,80 10,80 11,79 89,79 89,21 90,20: black
picture 70,44,86,56
text "one" at 14,54 in 10,20,90,80: foreColor
)", nullptr},
	{"Windows", "label: one; textAlign: center; showIcon: true; icon: 1001; rect: 10,20,90,80", R"(
fill 12,22,88,78: backColor
fill polygon 11,21 90,21 90,22 12,22 12,80 11,80: topColor
fill polygon 12,22 89,22 89,23 13,23 13,79 12,79: backColor
fill polygon 89,79 11,79 12,78 88,78 88,22 89,21: bottomColor
fill polygon 90,80 10,80 11,79 89,79 89,21 90,20: black
picture 42,37,58,49
text "one" around 50,71 in 10,20,90,80: foreColor
)", R"(
fill 12,22,88,78: backColor
fill polygon 11,21 90,21 90,22 12,22 12,80 11,80: topColor
fill polygon 12,22 89,22 89,23 13,23 13,79 12,79: backColor
fill polygon 89,79 11,79 12,78 88,78 88,22 89,21: bottomColor
fill polygon 90,80 10,80 11,79 89,79 89,21 90,20: black
picture 42,37,58,49
text "one" around 50,73 in 10,20,90,80: foreColor
)"},
	{"Windows", "label: one; textAlign: right; showIcon: true; icon: 1001; rect: 10,20,90,80; hilite: true", R"(
fill 12,22,88,78: backColor
fill polygon 11,21 90,21 90,22 12,22 12,80 11,80: black
fill polygon 12,22 89,22 89,23 13,23 13,79 12,79: bottomColor
fill polygon 89,79 11,79 12,78 88,78 88,22 89,21: backColor
fill polygon 90,80 10,80 11,79 89,79 89,21 90,20: topColor
picture 15,45,31,57
text "one" up to 87,55 in 10,20,90,80: foreColor
)", nullptr},
	{"Windows", "label: one; showIcon: true; icon: 1001; showName: false", R"(
fill 12,22,88,42: backColor
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
picture 42,26,58,38
)", nullptr},
	{"Windows", "label: one; showIcon: true; icon: 1001; iconGravity: topLeft; rect: 10,20,90,80", R"(
fill 12,22,88,78: backColor
fill polygon 11,21 90,21 90,22 12,22 12,80 11,80: topColor
fill polygon 12,22 89,22 89,23 13,23 13,79 12,79: backColor
fill polygon 89,79 11,79 12,78 88,78 88,22 89,21: bottomColor
fill polygon 90,80 10,80 11,79 89,79 89,21 90,20: black
picture 16,26,32,38
text "one" around 50,54 in 10,20,90,80: foreColor
)", nullptr},
	{"Windows", "label: one; showIcon: true; icon: 1001; iconGravity: bottomRight; rect: 10,20,90,80", R"(
fill 12,22,88,78: backColor
fill polygon 11,21 90,21 90,22 12,22 12,80 11,80: topColor
fill polygon 12,22 89,22 89,23 13,23 13,79 12,79: backColor
fill polygon 89,79 11,79 12,78 88,78 88,22 89,21: bottomColor
fill polygon 90,80 10,80 11,79 89,79 89,21 90,20: black
picture 68,62,84,74
text "one" around 50,54 in 10,20,90,80: foreColor
)", nullptr},
	{"Windows", "label: one; style: checkbox; showIcon: true; icon: 1001; hilite: true", R"(
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
picture 71,27,87,39
text "one" at 15,37 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows", "label: one; style: checkbox; textAlign: center; disabled: true", R"(
text "one" around 51,37 in 10,20,90,44: topColor
text "one" around 50,36 in 10,20,90,44: bottomColor
fill polygon 13,27 25,27 25,28 14,28 14,39 13,39: bottomColor
fill polygon 14,28 24,28 24,29 15,29 15,38 14,38: black
fill polygon 24,38 13,38 14,37 23,37 23,28 24,27: backColor
fill polygon 25,39 12,39 13,38 24,38 24,27 25,26: topColor
)", nullptr},
	{"Windows", "label: one; blendLevel: 50; ink: blendMultiply", R"(
layer, ink 39, opacity 127
fill 12,22,88,42: backColor
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "one" around 50,36 in 10,20,90,44: foreColor
end of the layer
)", nullptr},
	{"Windows", "label: one; blendLevel: 50; ink: blendMultiply; sprite", R"(
fill 12,22,88,42: backColor
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "one" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows", "label: one; blendLevel: 50; isolated", R"(
fill 12,22,88,42: backColor
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "one" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows", "label: one; with a shadow behind it", R"(
layer with effects around 10,20,90,44
fill 12,22,88,42: backColor
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "one" around 50,36 in 10,20,90,44: foreColor
end of the layer
)", nullptr},
	{"Windows", "label: one; backColor: 250,0,0; hiliteColor: 0,0,250; hilite: true", R"(
fill 12,22,88,42: #fafa00000000
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: black
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: bottomColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: #fafa00000000
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: topColor
text "one" around 51,37 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows", "label: one; hiliteColor: 0,0,250; hilite: true", R"(
fill 12,22,88,42: backColor
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: black
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: bottomColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: backColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: topColor
text "one" around 51,37 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows", "label: one; foreColor: 250,0,0; backColor: 0,250,0", R"(
fill 12,22,88,42: #0000fafa0000
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: #0000fafa0000
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "one" around 50,36 in 10,20,90,44: #fafa00000000
)", nullptr},
	{"Windows", "label: one; backPattern: 1001", R"(
fill 12,22,88,42: black pattern at 10,20
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: topColor pattern at 10,20
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "one" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows", "style: rectangle; label: one; showBorder: false; threeD: true", R"(
fill 10,20,90,44: backColor
text "one" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"Windows", "style: menu; menuMode: cascade; label: More; showBorder: false; autoArm: true; menu item; textAlign: center; rect: 10,20,150,44", R"(
fill 10,20,150,44: backColor
text "More" around 68,36 in 10,20,150,44: foreColor
fill polygon 141,32 137,36 137,28: black
)", R"(
fill 10,20,150,44: backColor
text "More" around 68,36 in 10,20,150,44: foreColor
fill polygon 141,32 137,36 137,28: foreColor
)"},
	{"Windows", "style: menu; menuMode: cascade; label: More; showBorder: false; autoArm: true; menu item; textAlign: right; rect: 10,20,150,44", R"(
fill 10,20,150,44: backColor
text "More" up to 122,36 in 10,20,150,44: foreColor
fill polygon 141,32 137,36 137,28: black
)", R"(
fill 10,20,150,44: backColor
text "More" up to 122,36 in 10,20,150,44: foreColor
fill polygon 141,32 137,36 137,28: foreColor
)"},
	{"Windows", "style: menu; menuMode: tabbed; rect: 10,20,210,120; text: ///; menuHistory: 2; shadowColor: 250,0,0", R"(
fill 12,41,208,118: backColor
fill 15,22,22,35: #fafa00000000
lines 14,35 14,24 16,22 23,22: topColor
text "" around 20,36 in 0,0,400,300: foreColor
fill 25,21,41,39: backColor
lines 24,36 24,22 26,20 36,20: topColor
lines 37,22 37,36: bottomColor
lines 37,21 38,22 38,36: black
text "" around 32,34 in 0,0,400,300: foreColor
fill 39,22,46,35: #fafa00000000
lines 39,23 40,22 47,22: topColor
lines 48,24 48,35: bottomColor
lines 48,23 49,24 49,35: black
text "" around 44,36 in 0,0,400,300: foreColor
lines 12,118 12,36 24,36: topColor
lines 39,36 208,36: topColor
lines 12,118 208,118 208,37: bottomColor
lines 11,119 209,119 209,37: black
)", nullptr},
	{"Mac", "label: one; default; disabled: true", R"(
fill 11,21,89,43: backColor
lines 10,17 89,17 92,20 92,43 89,46 10,46 7,43 7,20 10,17: gray
lines 12,20 87,20 89,22 89,41 87,43 12,43 10,41 10,22 12,20: gray
text "one" around 50,36 in 10,20,90,44: gray
)", nullptr},
	{"Mac", "style: menu; menuMode: option; label: one; with its menu", R"(
fill 12,22,88,42: hiliteColor
fill polygon 11,21 67,21 67,22 12,22 12,43 11,43: bottomColor
fill polygon 67,43 11,43 12,42 66,42 66,22 67,21: topColor
lines 12,20 87,20 89,22 89,41 87,43 12,43 10,41 10,22 12,20: black
fill polygon 68,22 88,22 88,23 69,23 69,42 68,42: bottomColor
fill polygon 88,42 68,42 69,41 87,41 87,23 88,22: topColor
lines 68,42 87,42 87,41 88,41 88,22: #707070707070
fill polygon 74,30 81,30 78,27 77,27 74,30: menuColor
lines 74,30 81,30 78,27 77,27 74,30: menuColor
fill polygon 74,34 81,34 78,37 77,37 74,34: menuColor
lines 74,34 81,34 78,37 77,37 74,34: menuColor
text "one" around 38,36 in 10,20,66,44: foreColor
)", nullptr},
	{"theme", "label: OK", R"(
theme: push button 10,20,90,44
text "OK" around 50,36 in 10,20,90,44: foreColor
)", R"(
theme: push button 10,20,90,44, no default
text "OK" around 50,36 in 10,20,90,44: foreColor
)"},
	{"theme", "label: OK; hilite: true; default", R"(
theme: push button 10,20,90,44, pressed, hilited, default
text "OK" around 51,37 in 10,20,90,44: foreColor
)", R"(
theme: push button 10,20,90,44, pressed, hilited, default, no default
text "OK" around 51,37 in 10,20,90,44: foreColor
)"},
	{"theme", "label: OK; disabled: true", R"(
theme: push button 10,20,90,44, disabled
text "OK" around 51,37 in 10,20,90,44: topColor
text "OK" around 50,36 in 10,20,90,44: bottomColor
)", R"(
theme: push button 10,20,90,44, disabled, no default
text "OK" around 51,37 in 10,20,90,44: topColor
text "OK" around 50,36 in 10,20,90,44: bottomColor
)"},
	{"theme", "label: OK; focused", R"(
theme: push button 10,20,90,44, focused
text "OK" around 50,36 in 10,20,90,44: foreColor
)", R"(
theme: push button 10,20,90,44, focused, no default
text "OK" around 50,36 in 10,20,90,44: foreColor
)"},
	{"theme", "label: OK; backColor: 250,0,0", R"(
fill 12,22,88,42: #fafa00000000
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: #fafa00000000
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"theme", "style: rectangle; label: OK", R"(
theme: bevel button 10,20,90,44
text "OK" around 50,36 in 10,20,90,44: foreColor
)", R"(
theme: bevel button 10,20,90,44, no default
text "OK" around 50,36 in 10,20,90,44: foreColor
)"},
	{"theme", "style: shadow; label: OK", R"(
fill 12,22,84,38: backColor
fill 14,40,90,44: shadowColor
fill 86,24,90,44: shadowColor
fill polygon 11,21 86,21 86,22 12,22 12,40 11,40: topColor
fill polygon 12,22 85,22 85,23 13,23 13,39 12,39: backColor
fill polygon 85,39 11,39 12,38 84,38 84,22 85,21: bottomColor
fill polygon 86,40 10,40 11,39 85,39 85,21 86,20: black
text "OK" around 48,34 in 10,20,90,44: foreColor
)", nullptr},
	{"theme", "style: checkbox; label: OK; hilite: true", R"(
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "OK" at 17,37 in 10,20,90,44: foreColor
theme: check box 14,20,14,44, hilited
)", nullptr},
	{"theme", "style: radioButton; label: OK; disabled: true", R"(
text "OK" at 18,38 in 10,20,90,44: topColor
text "OK" at 17,37 in 10,20,90,44: bottomColor
theme: radio button 14,20,14,44, disabled
)", nullptr},
	{"theme", "style: menu; menuMode: pulldown; label: File", R"(
fill 12,22,88,42: backColor
theme: pulldown 10,20,90,44
text "File" around 50,36 in 10,20,90,44: foreColor
)", R"(
theme: pulldown 10,20,90,44
text "File" around 50,36 in 10,20,90,44: foreColor
)"},
#if defined(TARGET_PLATFORM_LINUX)
	{"theme", "style: menu; menuMode: pulldown; label: File; showBorder: false; armed", R"(
fill 10,20,90,44: hiliteColor
fill 10,20,90,44: backColor
theme: menu hilite 10,20,90,44
text "File" around 50,36 in 10,20,90,44: backColor
)", nullptr},
#endif
	{"theme", "style: menu; menuMode: option; label: one", R"(
fill 12,22,88,42: menuColor
theme: option button 10,20,90,44
text "one" around 40,36 in 10,20,75,44: foreColor
)", R"(
theme: option button 10,20,90,44
text "one" around 40,36 in 10,20,75,44: foreColor
)"},
	{"theme", "style: menu; menuMode: comboBox; label: ", R"(
theme: widget 16 74,20,90,44, part 8
theme: combo box 10,20,90,44
fill 76,22,88,42: fieldColor
text "" around 78,36 with breaks in 76,22,88,42: foreColor
)", nullptr},
	{"theme", "style: menu; menuMode: cascade; label: More; showBorder: false; autoArm: true; menu item; textAlign: left; armed", R"(
fill 10,20,90,44: hiliteColor
fill 10,20,90,44: backColor
theme: menu hilite 10,20,90,44
text "More" at 14,36 in 10,20,90,44: backColor
fill polygon 81,32 77,36 77,28: black
)", R"(
fill 10,20,90,44: backColor
theme: menu hilite 10,20,90,44
text "More" at 14,36 in 10,20,90,44: backColor
fill polygon 81,32 77,36 77,28: backColor
)"},
	{"theme", "style: menu; menuMode: tabbed; rect: 10,20,210,120; text: (///; menuHistory: 2", R"(
theme: tab 13,22,24,41, disabled, left of the chosen one, first chosen, first
text "" around 17,37 in 0,0,400,300: topColor
text "" around 17,36 in 0,0,400,300: bottomColor
theme: tab pane 10,40,210,120, open from 12 for 10
theme: tab 22,20,33,41, hilited
text "" around 26,34 in 0,0,400,300: foreColor
theme: tab 31,22,42,41, right of the chosen one, last
text "" around 35,36 in 0,0,400,300: foreColor
)", R"(
theme: tab 13,22,24,41, disabled, left of the chosen one, first chosen, first
text "" around 17,37 in 0,0,400,300: topColor
text "" around 17,36 in 0,0,400,300: bottomColor
theme: tab pane 10,40,210,120, open from 12 for 10
theme: tab 22,20,33,41, hilited
text "" around 26,34 in 0,0,400,300: backColor
theme: tab 31,22,42,41, right of the chosen one, last
text "" around 35,36 in 0,0,400,300: foreColor
)"},
	{"theme", "style: menu; menuMode: tabbed; rect: 10,20,210,120; text: //(/; menuHistory: 1; under the mouse", R"(
theme: tab pane 10,40,210,120, open from 3 for 10
theme: tab 13,20,24,41, hilited, first chosen, first
text "" around 17,34 in 0,0,400,300: foreColor
theme: tab 22,22,33,41, right of the chosen one
text "" around 26,36 in 0,0,400,300: foreColor
theme: tab 31,22,42,41, disabled, under the mouse, last
text "" around 35,37 in 0,0,400,300: topColor
text "" around 35,36 in 0,0,400,300: bottomColor
)", R"(
theme: tab pane 10,40,210,120, open from 3 for 10
theme: tab 13,20,24,41, hilited, first chosen, first
text "" around 17,34 in 0,0,400,300: backColor
theme: tab 22,22,33,41, right of the chosen one
text "" around 26,36 in 0,0,400,300: foreColor
theme: tab 31,22,42,41, disabled, under the mouse, last
text "" around 35,37 in 0,0,400,300: topColor
text "" around 35,36 in 0,0,400,300: bottomColor
)"},
	{"theme", "style: menu; menuMode: tabbed; rect: 10,20,210,120; text: ///; menuHistory: 3; disabled: true", R"(
theme: tab 13,22,24,41, disabled, first chosen, first
text "" around 17,37 in 0,0,400,300: topColor
text "" around 17,36 in 0,0,400,300: bottomColor
theme: tab 22,22,33,41, disabled, left of the chosen one
text "" around 26,37 in 0,0,400,300: topColor
text "" around 26,36 in 0,0,400,300: bottomColor
theme: tab pane 10,40,210,120, disabled, open from 21 for 10
theme: tab 31,20,42,41, disabled, hilited, last
text "" around 35,35 in 0,0,400,300: topColor
text "" around 35,34 in 0,0,400,300: bottomColor
)", nullptr},
	{"theme", "style: menu; menuMode: tabbed; rect: 10,20,30,120; text: ///; menuHistory: 1", R"(
theme: tab pane 10,40,30,120, open from 3 for 10
theme: tab 13,20,24,41, hilited, first chosen, first
text "" around 17,34 in 0,0,400,300: foreColor
text "" around 26,36 in 0,0,400,300: foreColor
text "" around 35,36 in 0,0,400,300: foreColor
)", R"(
theme: tab pane 10,40,30,120, open from 3 for 10
theme: tab 13,20,24,41, hilited, first chosen, first
text "" around 17,34 in 0,0,400,300: backColor
text "" around 26,36 in 0,0,400,300: foreColor
text "" around 35,36 in 0,0,400,300: foreColor
)"},
	{"theme of menus", "style: menu; menuMode: pulldown; label: File; in the menu bar", R"(
theme: menu header 0,0,400,300
text "File" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"theme of menus", "style: menu; menuMode: cascade; label: More; menu item; textAlign: left", R"(
theme: menu item 0,0,400,300
text "More" at 14,36 in 10,20,90,44: foreColor
)", nullptr},
	{"theme of menus", "style: checkbox; label: On; hilite: true; menu item; disabled: true", R"(
theme: menu item 0,0,400,300
text "On" at 14,36 in 10,20,90,44: gray
)", nullptr},
	{"theme of panes", "style: menu; menuMode: tabbed; rect: 10,20,210,120; text: ///; menuHistory: 2", R"(
theme: tab pane 10,35,210,120, open from 0 for 0
theme: tab 13,22,24,51, left of the chosen one, first chosen, first
text "" around 17,41 in 0,0,400,300: foreColor
theme: tab 22,20,33,51, hilited
text "" around 26,39 in 0,0,400,300: foreColor
theme: tab 31,22,42,51, right of the chosen one, last
text "" around 35,41 in 0,0,400,300: foreColor
)", R"(
theme: tab pane 10,35,210,120, open from 0 for 0
theme: tab 13,22,24,51, left of the chosen one, first chosen, first
text "" around 17,41 in 0,0,400,300: foreColor
theme: tab 22,20,33,51, hilited
text "" around 26,39 in 0,0,400,300: backColor
theme: tab 31,22,42,51, right of the chosen one, last
text "" around 35,41 in 0,0,400,300: foreColor
)"},
	{"theme of panes", "style: menu; menuMode: tabbed; rect: 10,20,210,120; text: ///; menuHistory: 1; clicked; pressed", R"(
theme: tab pane 10,35,210,120, open from 3 for 10
theme: tab 13,20,24,51, hilited, first chosen, first
text "" around 17,39 in 0,0,400,300: foreColor
theme: tab 22,22,33,51, right of the chosen one
text "" around 26,41 in 0,0,400,300: foreColor
theme: tab 31,22,42,51, pressed, under the mouse, last
text "" around 35,41 in 0,0,400,300: foreColor
)", R"(
theme: tab pane 10,35,210,120, open from 3 for 10
theme: tab 13,20,24,51, hilited, first chosen, first
text "" around 17,39 in 0,0,400,300: backColor
theme: tab 22,22,33,51, right of the chosen one
text "" around 26,41 in 0,0,400,300: foreColor
theme: tab 31,22,42,51, pressed, under the mouse, last
text "" around 35,41 in 0,0,400,300: foreColor
)"},
	{"theme without buttons", "label: OK", R"(
fill 12,22,88,42: backColor
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"theme without buttons", "style: rectangle; label: OK", R"(
fill 12,22,88,42: backColor
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: backColor
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
	{"theme without buttons", "style: menu; menuMode: tabbed; rect: 10,20,210,120; text: ///; menuHistory: 2", R"(
fill 12,41,208,118: backColor
fill 15,22,22,35: backColor
lines 14,35 14,24 16,22 23,22: topColor
text "" around 20,36 in 0,0,400,300: foreColor
fill 25,21,41,39: backColor
lines 24,36 24,22 26,20 36,20: topColor
lines 37,22 37,36: bottomColor
lines 37,21 38,22 38,36: black
text "" around 32,34 in 0,0,400,300: foreColor
fill 39,22,46,35: backColor
lines 39,23 40,22 47,22: topColor
lines 48,24 48,35: bottomColor
lines 48,23 49,24 49,35: black
text "" around 44,36 in 0,0,400,300: foreColor
lines 12,118 12,36 24,36: topColor
lines 39,36 208,36: topColor
lines 12,118 208,118 208,37: bottomColor
lines 11,119 209,119 209,37: black
)", R"(
fill 15,22,22,35: backColor
lines 14,35 14,24 16,22 23,22: topColor
text "" around 20,36 in 0,0,400,300: foreColor
fill 25,21,41,39: backColor
lines 24,36 24,22 26,20 36,20: topColor
lines 37,22 37,36: bottomColor
lines 37,21 38,22 38,36: black
text "" around 32,34 in 0,0,400,300: foreColor
fill 39,22,46,35: backColor
lines 39,23 40,22 47,22: topColor
lines 48,24 48,35: bottomColor
lines 48,23 49,24 49,35: black
text "" around 44,36 in 0,0,400,300: foreColor
lines 12,118 12,36 24,36: topColor
lines 39,36 208,36: topColor
lines 12,118 208,118 208,37: bottomColor
lines 11,119 209,119 209,37: black
)"},
	{"theme of metal", "label: OK; backColor: 250,0,0", R"(
fill 12,22,88,42: #fafa00000000
fill polygon 11,21 90,21 90,22 12,22 12,44 11,44: topColor
fill polygon 12,22 89,22 89,23 13,23 13,43 12,43: #fafa00000000
fill polygon 89,43 11,43 12,42 88,42 88,22 89,21: bottomColor
fill polygon 90,44 10,44 11,43 89,43 89,21 90,20: black
text "OK" around 50,36 in 10,20,90,44: foreColor
)", nullptr},
};

TEST_F(button_drawing, what_a_button_draws)
{
	for(const auto& t_case : k_drawings)
	{
		const char *t_drawing = t_case . drawing;
#if defined(_MACOSX)
		if (t_case . on_a_mac != nullptr)
			t_drawing = t_case . on_a_mac;
#elif !defined(X11) && !defined(_WINDOWS)
		// (The server's engine has no X11, and draws the dots of the focus as a Mac does)
		if (t_case . on_a_mac != nullptr && strstr(t_case . on_a_mac, "opaque dots") != nullptr)
			t_drawing = t_case . on_a_mac;
#endif
		for(const auto& t_look : split(t_case . look, ','))
			EXPECT_EQ("\n" + drawn_with(t_look, t_case . like), with_system_colours(t_drawing)) << t_look << ": " << t_case . like;
	}
}

// The words of a tab make it wider, and move all that are to its right
TEST_F(button_drawing, tabs_are_as_wide_as_their_words)
{
	auto t_widths = [&](const std::string& p_word) { return p_word . empty() ? 0 : width(p_word); };
	for(const char *t_look : {"Motif", "Windows", "Mac", "theme"})
	{
		// (Where each text is)
		auto t_places = [&](const std::string& p_tabs)
		{
			std::vector<std::pair<std::string, int>> t_found;
			for(const auto& t_line : split(drawn_with(t_look, "style: menu; menuMode: tabbed; rect: 10,20,390,120; textAlign: left; menuHistory: 2; text: " + p_tabs), '\n'))
				if (t_line . compare(0, 6, "text \"") == 0)
				{
					size_t t_end = t_line . find('"', 6);
					t_found . push_back({t_line . substr(6, t_end - 6), atoi(t_line . c_str() + t_end + 5)});
				}
			return t_found;
		};
		auto t_empty = t_places("///"), t_named = t_places("one/second/3");
		ASSERT_EQ(3u, t_empty . size()) << t_look;
		ASSERT_EQ(3u, t_named . size()) << t_look;
		int t_before = 0;
		for(size_t i = 0; i < 3; i++)
		{
			EXPECT_EQ(t_empty[i] . second + t_before, t_named[i] . second) << t_look << ": " << t_named[i] . first;
			t_before += t_widths(t_named[i] . first);
		}
	}
}

TEST_F(button_drawing, lines_under_and_through_the_label_are_as_long_as_it_is)
{
	// (A Mac has the label two points higher)
#if defined(_MACOSX)
	const int k_line = 34;
#else
	const int k_line = 36;
#endif
	int t_end = 14 + width("a label");
	auto t_line = [&](int p_y) { return "line 14," + std::to_string(p_y) + " " + std::to_string(t_end) + "," + std::to_string(p_y) + ": foreColor\n"; };
	std::string t_under = t_line(k_line + 1), t_through = t_line(k_line - 6);
	const std::string k_label = "label: a label; textAlign: left";
	std::string t_plain = drawn_with("Windows", k_label);
	EXPECT_EQ(t_plain + t_under, drawn_with("Windows", k_label + "; textStyle: underline"));
	EXPECT_EQ(t_plain + t_through, drawn_with("Windows", k_label + "; textStyle: strikeout"));
	EXPECT_EQ(t_plain + t_under + t_through, drawn_with("Windows", k_label + "; textStyle: underline,strikeout"));
}
