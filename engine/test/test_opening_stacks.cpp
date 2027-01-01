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

#include "closedstacks.h"
#include "currentstacks.h"
#include "font.h"
#include "foundation-system.h"
#include "graphics.h"
#include "inputstate.h"
#include "lockmessages.h"
#include "messagepath.h"
#include "oxttheme.h"
#include "redraw.h"
#include "graphics_util.h"
#include "scriptresult.h"
#include "stacklst.h"
#include "startup.h"
#include "util.h"

#include <functional>
#include <map>
#include <sstream>

#if defined(TARGET_PLATFORM_LINUX) && !defined(TARGET_SUBPLATFORM_ANDROID)
extern "C" int initialise_weak_link_glib(void);
extern "C" int initialise_weak_link_gobject(void);
#endif

// Where a stack opens, as what, and who is told what of it (OXTStack::openrect). The engine has
// no windows here, as with -ui, and the screens are those that a test names.

namespace
{

const struct { const char *name; Window_mode mode; } k_modes[] =
{
	{"closed", WM_CLOSED},
	{"toplevel", WM_TOP_LEVEL},
	{"locked", WM_TOP_LEVEL_LOCKED},
	{"modeless", WM_MODELESS},
	{"palette", WM_PALETTE},
	{"modal", WM_MODAL},
	{"sheet", WM_SHEET},
	{"pulldown", WM_PULLDOWN},
	{"popup", WM_POPUP},
	{"option", WM_OPTION},
	{"cascade", WM_CASCADE},
	{"combo", WM_COMBO},
	{"drawer", WM_DRAWER},
	{"tooltip", WM_TOOLTIP},
	{"license", WM_LICENSE},
	{"itself", WM_LAST},
};

Window_mode mode_of(const std::string& p_name)
{
	for(const auto& t_mode : k_modes)
		if (p_name == t_mode . name)
			return t_mode . mode;
	ADD_FAILURE() << "no such mode: " << p_name;
	return WM_LAST;
}

std::string name_of(Window_mode p_mode)
{
	for(const auto& t_mode : k_modes)
		if (p_mode == t_mode . mode)
			return t_mode . name;
	return std::to_string(p_mode);
}

std::string text_of(const OXTRectangle& p_rect)
{
	return std::to_string(p_rect . x) + "," + std::to_string(p_rect . y) + "," + std::to_string(p_rect . width) + "," + std::to_string(p_rect . height);
}

// What has happened, and what a message does as it comes
std::string s_told;
std::map<std::string, std::function<Exec_stat()>> s_handlers;

void tell(const std::string& p_what)
{
	s_told += (s_told . empty() ? "" : "; ") + p_what;
}

// A system with these screens, and with the mouse where a test says
class TestScreen : public OXTUIDC
{
public:
	std::vector<std::pair<OXTRectangle, OXTRectangle>> displays;
	OXTPoint mouse = OXTPointMake(0, 0);
	// What the one who sits there does while a dialog waits
	std::function<Boolean()> waited;

	bool platform_getdisplays(bool, OXTDisplayList& x_displays) override
	{
		for(const auto& t_display : displays)
			x_displays . add(t_display . first, t_display . second, 1.0);
		return !displays . empty();
	}

	void platform_boundrect(OXTRectangle& x_rect, Boolean p_title, Window_mode, Boolean p_resizable) override
	{
		tell("bound" + std::string(p_title ? ", titled" : "") + (p_resizable ? ", resizable" : ""));
		if (keep)
			x_rect . y = OXTU_max(x_rect . y, 100);
	}

	void platform_querymouse(int16_t& r_x, int16_t& r_y) override { r_x = mouse . x; r_y = mouse . y; }
	Boolean wait(real8, Boolean, Boolean) override { tell("waits"); return waited ? waited() : True; }

	// Whether the system moves a window that is above y = 100
	bool keep = false;
};

// An object that writes down its messages
template <class Base>
class Told : public Base
{
public:
	std::string who;

	Exec_stat handle(Handler_type, OXTNameRef p_message, OXTParameter *, OXTObject *) override
	{
		OXTAutoStringRefAsUTF8String t_name;
		EXPECT_TRUE(t_name . Lock(OXTNameGetString(p_message)));
		std::string t_message(*t_name);
		tell(t_message + who);
		auto t_handler = s_handlers . find(t_message);
		if (t_handler == s_handlers . end())
			return ES_NOT_HANDLED;
		// (It may take itself away)
		auto t_does = t_handler -> second;
		return t_does();
	}
};

class TestStack : public OXTStack
{
public:
	void place(const OXTRectangle& p_rect) { rect = p_rect; }
	void flag(uint4 p_flag, bool p_on) { if (p_on) flags |= p_flag; else flags &= ~p_flag; }
	void mark(uint4 p_state, bool p_on) { if (p_on) state |= p_state; else state &= ~p_state; }
	void title(bool p_on) { if (p_on) flags |= F_DECORATIONS, decorations = WD_TITLE; else flags |= F_DECORATIONS, decorations = 0; }
	void menu() { m_is_menu = true; }
	void last_line(int2 p_y) { lasty = p_y; }
	void style(Window_mode p_mode) { flags = (flags & ~F_STYLE) | (p_mode - WM_TOP_LEVEL_LOCKED); }
	void look_at(OXTCard *p_card) { curcard = p_card; }
};

class opening_a_stack : public EngineWithObjects
{
protected:
	TestScreen *m_screen = nil;
	bool m_had_ui = false;
	uint2 m_look = 0;

	void SetUp() override
	{
		EngineWithObjects::SetUp();
		ASSERT_TRUE(OXTSInitialize());
#if defined(TARGET_PLATFORM_LINUX) && !defined(TARGET_SUBPLATFORM_ANDROID)
		// (Pango is loaded with the list of fonts)
		ASSERT_TRUE(initialise_weak_link_glib() != 0 && initialise_weak_link_gobject() != 0);
#endif
		OXTGraphicsInitialize();
		ASSERT_TRUE(OXTFontInitialize());
		OXTPatternsInitialize();
		OXTOpenStacksInitialize();
		OXTClosedStacksInitialize();
		ASSERT_TRUE(OXTScriptResultInitialize());
		OXTMessagePathInitialize();
		OXTRedrawInitialize();
		m_had_ui = OXTStartupHasUI();
		OXTStartupSetHasUI(false);
		m_look = OXTThemeGetLook();
		delete OXTscreen;
		OXTScreenReplace(m_screen = new TestScreen);
	}

	void TearDown() override
	{
		s_handlers . clear();
		s_told . clear();
		OXTThemeSetLook(m_look);
		OXTInputSetMouseStack(nil);
		OXTDefaultStackSetForGood(nil);
		OXTStartupSetHasUI(m_had_ui);
		OXTScriptResultFinalize();
		OXTOpenStacksFinalize();
		OXTPatternsFinalize();
		OXTFontFinalize();
		OXTGraphicsFinalize();
		OXTSFinalize();
		EngineWithObjects::TearDown();
	}

	static OXTRectangle rect_of(const std::string& p_text)
	{
		int x = 0, y = 0, t_width = 0, t_height = 0;
		EXPECT_EQ(4, sscanf(p_text . c_str(), "%d,%d,%d,%d", &x, &y, &t_width, &t_height)) << p_text;
		return OXTRectangleMake(x, y, t_width, t_height);
	}

	static OXTPoint point_of(const std::string& p_text)
	{
		int x = 0, y = 0;
		EXPECT_EQ(2, sscanf(p_text . c_str(), "%d,%d", &x, &y)) << p_text;
		return OXTPointMake(x, y);
	}

	static TestStack *make(const char *p_name, const OXTRectangle& p_rect, std::vector<Told<OXTCard> *>& r_cards)
	{
		TestStack *t_stack = new TestStack;
		OXTNewAutoNameRef t_name;
		EXPECT_TRUE(OXTNameCreateWithNativeChars((const char_t *)p_name, strlen(p_name), &t_name));
		t_stack -> setname(*t_name);
		t_stack -> place(p_rect);
		t_stack -> setparent(OXTdispatcher);
		OXTdispatcher -> appendstack(t_stack);
		for(const char *t_who : {"", " of card 2"})
		{
			auto t_card = new Told<OXTCard>;
			t_card -> who = t_who;
			t_card -> setparent(t_stack);
			t_stack -> appendcard(t_card);
			r_cards . push_back(t_card);
		}
		t_stack -> look_at(r_cards . front());
		return t_stack;
	}

	// A stack opens, as the words say (mode_of's first, and then any of these):
	//   120x300, at 10,10             how large it is, and where it was
	//   from 300,200,100,40           the place of what opens it
	//   left right top bottom asrect  the side of it, or that place itself
	//   parent                        with the stack there as its parent
	//   one two none                  the screens: 1000 by 700 with a bar at its top, and beside it 800 by 600
	//   mouse 20,30, over             where the mouse is, and that it is over a stack at 500,300
	//   Motif Windows Mac             the look of the menus
	//   menu, line 30                 one of the engine's own menus, and where its last choice was
	//   styled palette                its own style
	//   moved printing untitled resizable hidden fixed dynamic
	//   frozen                        the screen is locked
	//   keep                          the system moves a window down to 100
	//   was palette, was iconicpalette   it was open so before
	//   twice aborted                 the one who sits there closes it the second time, or stops the handler
	//   when openCard goes|fails|deletes|breaks|closes|opens|moves 40,50
	//   told                          say also who was told what
	std::string opened(const std::string& p_like)
	{
		s_told . clear();
		s_handlers . clear();
		std::istringstream t_words(p_like);
		std::string t_word, t_mode, t_second;
		t_words >> t_mode;

		// (Of the making of these, no one is told)
		OXTMessagesSetLocked(true);
		std::vector<Told<OXTCard> *> t_cards, t_other_cards;
		// (The first stack is the home stack, which can't be deleted)
		TestStack *t_other = make("other", OXTRectangleMake(500, 300, 200, 100), t_other_cards);
		TestStack *t_stack = make("opening", OXTRectangleMake(10, 10, 120, 90), t_cards);
		OXTStackHandle t_alive(t_stack);
		t_other -> openrect(t_other -> getrect(), WM_TOP_LEVEL, nil, WP_DEFAULT, OP_NONE);
		// (Without a window it isn't told where it is)
		t_other -> view_setrect(t_other -> getrect());
		OXTDefaultStackSetForGood(t_other);
		OXTInputSetMouseStack(nil);
		OXTInputSetMouseLoc(0, 0);
		OXTThemeSetLook(LF_WIN95);
		t_stack -> title(true);
		t_stack -> flag(F_RESIZABLE, false);

		const auto t_one = std::make_pair(OXTRectangleMake(0, 0, 1000, 700), OXTRectangleMake(0, 24, 1000, 676));
		const auto t_two = std::make_pair(OXTRectangleMake(1000, 0, 800, 600), OXTRectangleMake(1000, 0, 800, 600));
		m_screen -> displays = {t_one};
		m_screen -> mouse = OXTPointMake(0, 0);
		m_screen -> keep = false;

		OXTRectangle t_from = OXTRectangleMake(300, 200, 100, 40);
		Window_position t_position = WP_DEFAULT;
		OXTStack *t_parent = nil;
		std::string t_was;
		bool t_say_all = false, t_frozen = false;
		int t_waits = 0;
		m_screen -> waited = [&]() -> Boolean { t_stack -> close(); return False; };
		while (t_words >> t_word)
		{
			int t_width, t_height;
			if (sscanf(t_word . c_str(), "%dx%d", &t_width, &t_height) == 2)
				t_stack -> place(OXTRectangleMake(t_stack -> getrect() . x, t_stack -> getrect() . y, t_width, t_height));
			else if (t_word == "at")
			{
				t_words >> t_second;
				OXTPoint t_at = point_of(t_second);
				t_stack -> place(OXTRectangleMake(t_at . x, t_at . y, t_stack -> getrect() . width, t_stack -> getrect() . height));
			}
			else if (t_word == "from") { t_words >> t_second; t_from = rect_of(t_second); }
			else if (t_word == "left") t_position = WP_PARENTLEFT;
			else if (t_word == "right") t_position = WP_PARENTRIGHT;
			else if (t_word == "top") t_position = WP_PARENTTOP;
			else if (t_word == "bottom") t_position = WP_PARENTBOTTOM;
			else if (t_word == "asrect") t_position = WP_ASRECT;
			else if (t_word == "parent") t_parent = t_other;
			else if (t_word == "one") m_screen -> displays = {t_one};
			else if (t_word == "two") m_screen -> displays = {t_one, t_two};
			else if (t_word == "none") m_screen -> displays = {};
			else if (t_word == "mouse") { t_words >> t_second; m_screen -> mouse = point_of(t_second); OXTInputSetMouseLoc(m_screen -> mouse . x, m_screen -> mouse . y); }
			else if (t_word == "over") OXTInputSetMouseStack(t_other);
			else if (t_word == "Motif") OXTThemeSetLook(LF_MOTIF);
			else if (t_word == "Windows") OXTThemeSetLook(LF_WIN95);
			else if (t_word == "Mac") OXTThemeSetLook(LF_MAC);
			else if (t_word == "menu") t_stack -> menu();
			else if (t_word == "line") { t_words >> t_second; t_stack -> last_line(atoi(t_second . c_str())); }
			else if (t_word == "moved") t_stack -> mark(CS_BEEN_MOVED, true);
			else if (t_word == "printing") t_stack -> flag(F_FORMAT_FOR_PRINTING, true);
			else if (t_word == "untitled") t_stack -> title(false);
			else if (t_word == "resizable") t_stack -> flag(F_RESIZABLE, true);
			else if (t_word == "hidden") t_stack -> flag(F_VISIBLE, false);
			else if (t_word == "fixed") t_stack -> flag(F_CANT_MODIFY, true);
			else if (t_word == "dynamic") t_stack -> flag(F_DYNAMIC_PATHS, true);
			else if (t_word == "frozen") t_frozen = true;
			else if (t_word == "keep") m_screen -> keep = true;
			else if (t_word == "aborted") m_screen -> waited = [&]() -> Boolean { return True; };
			else if (t_word == "twice") m_screen -> waited = [&]() -> Boolean { if (++t_waits == 2) t_stack -> close(); return False; };
			else if (t_word == "styled") { t_words >> t_second; t_stack -> style(mode_of(t_second)); }
			else if (t_word == "was") t_words >> t_was;
			else if (t_word == "told") t_say_all = true;
			else if (t_word == "when")
			{
				std::string t_message, t_does;
				t_words >> t_message >> t_does;
				if (t_does == "goes")
					s_handlers[t_message] = [=]() { s_handlers . erase(t_message); return t_stack -> setcard(t_cards[1], False, False); };
				else if (t_does == "fails")
					s_handlers[t_message] = []() { return ES_ERROR; };
				else if (t_does == "deletes")
					s_handlers[t_message] = [=]()
					{
						EXPECT_TRUE(t_stack -> del(true));
						t_stack -> scheduledelete(false);
						return ES_NORMAL;
					};
				else if (t_does == "breaks")
					s_handlers[t_message] = [=]()
					{
						EXPECT_TRUE(t_stack -> del(true));
						t_stack -> scheduledelete(false);
						return ES_ERROR;
					};
				else if (t_does == "opens")
					s_handlers[t_message] = [=]()
					{
						s_handlers . erase(t_message);
						return t_stack -> openrect(OXTRectangleMake(0, 0, 50, 50), WM_PALETTE, nil, WP_DEFAULT, OP_NONE);
					};
				else if (t_does == "closes")
					s_handlers[t_message] = [=]() { t_stack -> close(); return ES_NORMAL; };
				else if (t_does == "moves")
				{
					t_words >> t_second;
					OXTPoint t_at = point_of(t_second);
					s_handlers[t_message] = [=]() { t_stack -> place(OXTRectangleMake(t_at . x, t_at . y, t_stack -> getrect() . width, t_stack -> getrect() . height)); return ES_NORMAL; };
				}
				else
					ADD_FAILURE() << p_like << ": " << t_does;
			}
			else
				ADD_FAILURE() << p_like << ": " << t_word;
		}
		if (!t_was . empty())
		{
			const bool t_iconic = t_was . compare(0, 6, "iconic") == 0;
			auto t_handlers = s_handlers;
			s_handlers . clear();
			t_stack -> openrect(OXTRectangleMake(0, 0, 50, 50), mode_of(t_was . substr(t_iconic ? 6 : 0)), nil, WP_DEFAULT, OP_NONE);
			t_stack -> mark(CS_ICONIC, t_iconic);
			s_handlers = t_handlers;
		}
		OXTMessagesSetLocked(false);
		s_told . clear();
		if (t_frozen)
			OXTRedrawLockScreen();
		uint2 t_lock_before, t_lock_after;
		OXTRedrawSaveLockScreen(t_lock_before);
		OXTRectangle t_before = t_stack -> getrect();

		Exec_stat t_stat = t_stack -> openrect(t_from, mode_of(t_mode), t_parent, t_position, OP_NONE);

		OXTRedrawSaveLockScreen(t_lock_after);
		std::string t_result;
		const bool t_gone = !t_alive || t_stack -> isdeleted();
		if (t_gone)
			t_result = "gone";
		else
		{
			t_result = OXTU_equal_rect(t_before, t_stack -> getrect()) ? "stays" : text_of(t_stack -> getrect());
			if (name_of(t_stack -> getmode()) != t_mode)
				t_result += ", " + name_of(t_stack -> getmode());
			if (!t_stack -> getopened())
				t_result += ", not open";
		}
		if (t_stat != ES_NORMAL)
			t_result += t_stat == ES_ERROR ? ", an error" : ", not handled";
		if (t_lock_before != t_lock_after)
			t_result += ", the screen was locked " + std::to_string(t_lock_before) + " times and is " + std::to_string(t_lock_after);
		if (OXTMessagesAreLocked())
			t_result += ", messages stay locked";
		if (t_say_all)
		{
			// (as it is for the next handler)
			OXTDefaultStackReset();
			if (OXTDefaultStackGet() == t_stack)
				t_result += ", the default stack";
			t_result += ": " + s_told;
		}

		// As before
		s_handlers . clear();
		OXTMessagesSetLocked(true);
		OXTRedrawRestoreLockScreen(0);
		OXTeerror -> clear();
		if (!t_gone)
		{
			if (t_stack -> getopened())
				t_stack -> close();
			OXTdispatcher -> removestack(t_stack);
			delete t_stack;
		}
		OXTInputSetMouseStack(nil);
		OXTDefaultStackSetForGood(nil);
		t_other -> close();
		OXTdispatcher -> removestack(t_other);
		delete t_other;
		return t_result;
	}
};

}

////////////////////////////////////////////////////////////////////////////////

// As the words before the "=" say (opened()), and what comes of it: where the stack is then, or
// that it stays where it was; what it is when it is not what was asked for; and, with "told",
// who was told what, in that order
static const char *k_openings[] =
{
	"toplevel = stays",
	"locked = stays",
	"modeless = stays",
	"palette = stays",
	"modal = 290,175,120,90, closed, not open",
	"sheet = 290,175,120,90, closed, not open",
	"license = 290,175,120,90",
	"itself = stays, toplevel",
	"itself styled palette = stays, palette",
	"itself styled modal = 290,175,120,90, closed, not open",
	"itself styled modeless = stays, modeless",
	"toplevel fixed = stays, locked",
	"toplevel keep = 10,100,120,90",
	"palette keep untitled = 10,100,120,90",
	"toplevel at -500,-500 = stays",
	"toplevel two at 1700,500 900x700 = stays",
	"modal from 0,0,20,20 300x200 = -140,-90,300,200, closed, not open",
	"modal two from 1700,500,200,200 = 1740,555,120,90, closed, not open",
	"license from 0,0,1000,700 = 440,305,120,90",
	"license two from 1700,500,80,80 200x200 = 1640,440,200,200",
	"drawer = stays",
	"drawer parent = 162,175,120,90",
	"drawer left parent = 162,175,120,90",
	"drawer right parent = 418,175,120,90",
	"drawer top parent = 290,85,120,90",
	"drawer bottom parent = 290,265,120,90",
	"drawer left parent 120x50 = 162,195,120,50",
	"drawer top parent 400x50 = 250,125,200,50",
	"pulldown = 300,240,120,90",
	"pulldown 120x200 = 300,240,120,200",
	"pulldown 120x440 = 300,240,120,440",
	"pulldown 120x460 = 300,240,120,452",
	"pulldown 120x700 = 300,240,120,452",
	"pulldown 120x900 menu = 300,240,120,452",
	"pulldown 120x700 menu from 300,600,100,40 = 300,32,120,600",
	"pulldown 120x200 menu from 300,640,100,40 = 300,440,120,200",
	"pulldown from 950,100,40,20 = 872,120,120,90",
	"pulldown from -60,100,40,20 = 8,120,120,90",
	"pulldown from 300,-30,40,20 = 300,32,120,90",
	"pulldown from 300,690,40,20 = 300,600,120,90",
	"pulldown two from 980,100,40,20 = 1008,120,120,90",
	"pulldown two from 980,100,60,20 = 1008,120,120,90",
	"pulldown two from 1750,100,40,20 = 1672,120,120,90",
	"pulldown two from 1100,560,40,20 = 1100,470,120,90",
	"pulldown two from 1100,560,40,20 120x560 = 1100,8,120,560",
	"pulldown none = 300,240,120,90",
	"pulldown none 120x900 from 300,600,40,20 = 300,620,120,900",
	"combo = 300,240,120,90",
	"combo 120x440 = 300,240,120,440",
	"combo 120x460 = 300,240,120,460",
	"combo 120x900 = 300,240,120,900",
	"combo from 950,100,40,20 = 950,120,120,90",
	"combo two from 980,100,60,20 = 980,120,120,90",
	"combo two from 1700,580,60,20 = 1700,490,120,90",
	"combo from 300,640,100,40 = 300,550,120,90",
	"combo none = 300,240,120,90",
	"tooltip = 300,240,120,90",
	"tooltip from 950,660,1,20 = 950,570,120,90",
	"tooltip two from 995,100,1,20 = 880,120,120,90",
	"tooltip two from 1005,100,1,20 = 1005,120,120,90",
	"tooltip two from 1795,590,1,20 = 1795,500,120,90",
	"tooltip none = 300,240,120,90",
	"option = 300,240,120,90",
	"option Motif = 290,220,120,90",
	"option Mac = 290,220,120,90",
	"option Motif line 30 = 290,190,120,90",
	"option Motif line 300 120x400 = 290,32,120,400",
	"option Mac line 30 120x700 menu = 290,240,120,452",
	"option Mac two from 1750,300,100,20 = 1672,310,120,90",
	"option Motif from 300,640,100,40 120x300 = 290,340,120,300",
	"option Motif from 300,640,100,40 120x900 menu = 290,32,120,640",
	"option Motif from 300,40,100,40 120x900 menu = 290,80,120,612",
	"option Windows 120x460 = 300,240,120,460",
	"option Motif none = 290,220,120,90",
	"popup mouse 200,150 = 200,150,120,90",
	"popup mouse 950,650 = 872,602,120,90",
	"popup mouse 950,650 menu 120x300 = 872,392,120,300",
	"popup mouse 200,150 120x900 menu = 200,32,120,660",
	"popup mouse 200,650 120x900 = 200,32,120,660",
	"popup mouse 200,150 over = 700,450,120,90",
	"popup mouse 200,150 over two = 700,450,120,90",
	"popup mouse 495,20 over two = 872,320,120,90",
	"popup mouse 510,20 over two = 1010,320,120,90",
	"popup two mouse 990,300 = 872,300,120,90",
	"popup two mouse 1790,590 = 1672,502,120,90",
	"popup none mouse 900,900 = 900,900,120,90",
	"popup asrect = 300,200,100,40",
	"popup asrect from 990,690,300,200 = 692,492,300,200",
	"popup asrect two from 990,300,300,200 = 692,300,300,200",
	"popup asrect two from 1010,300,300,200 = 1010,300,300,200",
	"popup asrect from 300,200,100,900 menu = 300,32,100,660",
	"cascade = 396,196,120,90",
	"cascade from 900,200,80,20 = 784,196,120,90",
	"cascade from 60,200,900,20 = 872,196,120,90",
	"cascade from 860,200,100,20 menu = 744,196,120,90",
	"cascade from 300,600,80,20 120x300 = 376,322,120,300",
	"cascade from 300,600,80,20 120x900 menu = 376,54,120,600",
	"cascade from 300,40,80,20 120x900 menu = 376,38,120,632",
	"cascade from 900,600,80,20 120x300 = 784,322,120,300",
	"cascade two from 900,200,80,20 = 784,196,120,90",
	"cascade two from 1700,200,80,20 = 1584,196,120,90",
	"cascade two from 1010,200,780,20 = 1672,196,120,90",
	"cascade two from 1010,200,780,20 200x700 menu = 1592,198,200,372",
	"cascade none = 396,196,120,90",
	"pulldown moved = 300,240,120,90",
	"pulldown moved from 950,690,40,20 = 872,600,120,90",
	"pulldown printing two from 980,100,40,20 = 1008,120,120,90",
	"tooltip moved two from 995,100,1,20 = 995,120,120,90",
	"pulldown keep from 300,20,40,20 = 300,100,120,90",
	"pulldown keep two from 1100,20,40,20 = 1100,100,120,90",
	"popup keep mouse 200,40 = 200,100,120,90",
	"toplevel told = stays, the default stack: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"locked told = stays, the default stack: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"modeless told = stays: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"palette told untitled resizable = stays: bound, resizable; preOpenStack; preOpenCard; openStack; openCard",
	"modal told = 290,175,120,90, closed, not open: bound, titled; preOpenStack; preOpenCard; openStack; openCard; waits; closeCard; closeStack; focusOut",
	"modal told twice = 290,175,120,90, closed, not open: bound, titled; preOpenStack; preOpenCard; openStack; openCard; waits; waits; closeCard; closeStack; focusOut",
	"modal told aborted = 290,175,120,90, closed, not open, an error: bound, titled; preOpenStack; preOpenCard; openStack; openCard; waits; closeCard; closeStack; focusOut",
	"sheet told = 290,175,120,90, closed, not open: bound, titled; preOpenStack; preOpenCard; openStack; openCard; waits; closeCard; closeStack; focusOut",
	"sheet told parent = 290,175,120,90, closed, not open: bound, titled; preOpenStack; preOpenCard; openStack; openCard; waits; closeCard; closeStack; focusOut",
	"pulldown told = 300,240,120,90: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"popup told = 8,32,120,90: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"option told = 300,240,120,90: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"option told Mac = 290,220,120,90: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"cascade told = 396,196,120,90: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"combo told = 300,240,120,90: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"drawer told = stays: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"tooltip told = 300,240,120,90: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"license told = 290,175,120,90: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"itself told = stays, toplevel, the default stack: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"itself told was palette = stays, palette: ",
	"toplevel told was toplevel = stays, the default stack: ",
	"toplevel told was toplevel frozen = stays, the default stack: ",
	"toplevel told was iconictoplevel = stays, the default stack: ",
	"toplevel told was palette = stays, the default stack: bound, titled",
	"palette told was toplevel = stays, the default stack: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"palette told was palette = stays: ",
	"palette told was palette parent = stays: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"modal told was toplevel = 290,175,120,90, closed, not open, the default stack: bound, titled; preOpenStack; preOpenCard; openStack; openCard; waits; closeCard; closeStack; focusOut",
	"toplevel told was locked = stays, the default stack: bound, titled",
	"pulldown told was pulldown = stays: ",
	"toplevel told was modal = stays, the default stack: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"toplevel told hidden = stays, the default stack: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"modal told hidden = 290,175,120,90: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"pulldown told hidden = 300,240,120,90: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"toplevel told frozen = stays, the default stack: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"modal told frozen = 290,175,120,90, closed, not open: bound, titled; preOpenStack; preOpenCard; openStack; openCard; waits; closeCard; closeStack; focusOut",
	"pulldown told frozen = 300,240,120,90: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"toplevel told moved = stays, the default stack: preOpenStack; preOpenCard; openStack; openCard",
	"toplevel told printing = stays, the default stack: preOpenStack; preOpenCard; openStack; openCard",
	"toplevel told when preOpenStack moves 40,50 = 40,50,120,90, the default stack: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"pulldown told when preOpenStack moves 400,500 = 400,500,120,90: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"pulldown told two when preOpenStack moves 1750,500 = 1672,500,120,90: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"pulldown told two when preOpenCard moves 990,500 = 1008,500,120,90: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"popup told two mouse 20,50 when preOpenCard moves 1900,500 = 1672,500,120,90: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"cascade told two when preOpenCard moves 1900,500 = 1672,500,120,90: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"combo told two when preOpenCard moves 1900,500 = 1900,500,120,90: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"modal told when openCard moves 5,5 = 5,5,120,90, closed, not open: bound, titled; preOpenStack; preOpenCard; openStack; openCard; waits; closeCard; closeStack; focusOut",
	"toplevel told when preOpenStack goes = stays, the default stack: bound, titled; preOpenStack; closeCard; focusOut; preOpenCard of card 2; openCard of card 2; openStack of card 2",
	"toplevel told when preOpenCard goes = stays, the default stack: bound, titled; preOpenStack; preOpenCard; closeCard; focusOut; preOpenCard of card 2; openCard of card 2; openStack of card 2",
	"toplevel told when openStack goes = stays, the default stack: bound, titled; preOpenStack; preOpenCard; openStack; closeCard; focusOut; preOpenCard of card 2; openCard of card 2",
	"toplevel told when openCard goes = stays, the default stack: bound, titled; preOpenStack; preOpenCard; openStack; openCard; closeCard; focusOut; preOpenCard of card 2; openCard of card 2",
	"modal told when preOpenStack goes = 290,175,120,90, closed, not open: bound, titled; preOpenStack; closeCard; focusOut; preOpenCard of card 2; openCard of card 2; openStack of card 2; waits; closeCard of card 2; closeStack of card 2; focusOut of card 2",
	"modal told when openCard goes = 290,175,120,90, closed, not open: bound, titled; preOpenStack; preOpenCard; openStack; openCard; closeCard; focusOut; preOpenCard of card 2; openCard of card 2; waits; closeCard of card 2; closeStack of card 2; focusOut of card 2",
	"pulldown told when preOpenCard goes = 300,240,120,90: bound, titled; preOpenStack; preOpenCard; closeCard; preOpenCard of card 2; openCard of card 2; openStack of card 2",
	"toplevel told when preOpenStack fails = stays, an error, the default stack: bound, titled; preOpenStack",
	"toplevel told when preOpenCard fails = stays, an error, the default stack: bound, titled; preOpenStack; preOpenCard",
	"toplevel told when openStack fails = stays, an error, the default stack: bound, titled; preOpenStack; preOpenCard; openStack",
	"toplevel told when openCard fails = stays, an error, the default stack: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"palette told when preOpenStack fails = stays, an error: bound, titled; preOpenStack",
	"palette told when openCard fails = stays, an error: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"modal told when preOpenCard fails = 290,175,120,90, an error: bound, titled; preOpenStack; preOpenCard",
	"modal told when openStack fails = 290,175,120,90, an error: bound, titled; preOpenStack; preOpenCard; openStack",
	"pulldown told when preOpenStack fails = 300,240,120,90, an error: bound, titled; preOpenStack",
	"pulldown told when openCard fails = 300,240,120,90, an error: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"toplevel told hidden when openStack fails = stays, an error, the default stack: bound, titled; preOpenStack; preOpenCard; openStack",
	"palette told hidden when openCard fails = stays, an error: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"palette told hidden when openCard goes = stays: bound, titled; preOpenStack; preOpenCard; openStack; openCard; closeCard; focusOut; preOpenCard of card 2; openCard of card 2",
	"palette told was toplevel when openCard fails = stays, an error, the default stack: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"toplevel told when preOpenStack closes = stays, closed, not open, the default stack: bound, titled; preOpenStack; closeCard; closeStack; focusOut; preOpenCard; openStack; openCard",
	"toplevel told when openStack closes = stays, closed, not open, the default stack: bound, titled; preOpenStack; preOpenCard; openStack; closeCard; closeStack; focusOut; openCard",
	"toplevel told when openCard closes = stays, closed, not open, the default stack: bound, titled; preOpenStack; preOpenCard; openStack; openCard; closeCard; closeStack; focusOut",
	"palette told when preOpenCard closes = stays, closed, not open: bound, titled; preOpenStack; preOpenCard; closeCard; closeStack; focusOut; openStack; openCard",
	"palette told when openCard closes = stays, closed, not open: bound, titled; preOpenStack; preOpenCard; openStack; openCard; closeCard; closeStack; focusOut",
	"modal told when preOpenStack closes = 290,175,120,90, closed, not open: bound, titled; preOpenStack; closeCard; closeStack; focusOut; preOpenCard; openStack; openCard",
	"modal told when openCard closes = 290,175,120,90, closed, not open: bound, titled; preOpenStack; preOpenCard; openStack; openCard; closeCard; closeStack; focusOut",
	"pulldown told when preOpenStack closes = 300,240,120,90, closed, not open: bound, titled; preOpenStack; closeCard; closeStack; preOpenCard; openStack; openCard",
	"pulldown told when openCard closes = 300,240,120,90, closed, not open: bound, titled; preOpenStack; preOpenCard; openStack; openCard; closeCard; closeStack",
	"toplevel told when preOpenStack deletes = gone: bound, titled; preOpenStack; closeCard; closeStack; focusOut; deleteStack",
	"toplevel told when preOpenCard deletes = gone: bound, titled; preOpenStack; preOpenCard; closeCard; closeStack; focusOut; deleteStack",
	"toplevel told when openStack deletes = gone: bound, titled; preOpenStack; preOpenCard; openStack; closeCard; closeStack; focusOut; deleteStack",
	"toplevel told when openCard deletes = gone: bound, titled; preOpenStack; preOpenCard; openStack; openCard; closeCard; closeStack; focusOut; deleteStack",
	"palette told when preOpenCard deletes = gone: bound, titled; preOpenStack; preOpenCard; closeCard; closeStack; focusOut; deleteStack",
	"palette told when openCard deletes = gone: bound, titled; preOpenStack; preOpenCard; openStack; openCard; closeCard; closeStack; focusOut; deleteStack",
	"modal told when preOpenStack deletes = gone: bound, titled; preOpenStack; closeCard; closeStack; focusOut; deleteStack",
	"modal told when openCard deletes = gone: bound, titled; preOpenStack; preOpenCard; openStack; openCard; closeCard; closeStack; focusOut; deleteStack",
	"pulldown told when preOpenCard deletes = gone: bound, titled; preOpenStack; preOpenCard; closeCard; closeStack; deleteStack",
	"pulldown told when openStack deletes = gone: bound, titled; preOpenStack; preOpenCard; openStack; closeCard; closeStack; deleteStack",
	"toplevel told hidden when openCard deletes = gone: bound, titled; preOpenStack; preOpenCard; openStack; openCard; closeCard; closeStack; focusOut; deleteStack",
	"palette told frozen when preOpenStack fails = stays, an error: bound, titled; preOpenStack",
	"palette told frozen when openCard fails = stays, an error: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"toplevel told frozen when openCard fails = stays, an error, the default stack: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"sheet told hidden = 290,175,120,90: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"sheet told parent hidden = 290,175,120,90: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"itself told was palette moved = stays, palette: ",
	"palette told was palette hidden = stays: ",
	"toplevel told was toplevel moved fixed = stays, locked, the default stack: ",
	"toplevel told dynamic = stays, the default stack: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"toplevel told dynamic was toplevel = stays, the default stack: ",
	"toplevel told when preOpenStack breaks = gone, an error: bound, titled; preOpenStack; closeCard; closeStack; focusOut; deleteStack",
	"modal told when preOpenCard breaks = gone, an error: bound, titled; preOpenStack; preOpenCard; closeCard; closeStack; focusOut; deleteStack",
	"pulldown told when preOpenCard breaks = gone, an error: bound, titled; preOpenStack; preOpenCard; closeCard; closeStack; deleteStack",
	"toplevel told when preOpenStack opens = stays, the default stack: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"toplevel told when openCard opens = stays, the default stack: bound, titled; preOpenStack; preOpenCard; openStack; openCard",
	"toplevel told when closeStack opens when openCard closes = stays, closed, not open, the default stack: bound, titled; preOpenStack; preOpenCard; openStack; openCard; closeCard; closeStack; focusOut",
	"toplevel told when openCard opens when openStack closes = stays, closed, not open, the default stack: bound, titled; preOpenStack; preOpenCard; openStack; closeCard; closeStack; focusOut; openCard",
};

TEST_F(opening_a_stack, by_kind_place_and_screen)
{
	for(const std::string t_opening : k_openings)
	{
		size_t t_at = t_opening . find(" = ");
		std::string t_expected = t_opening . substr(t_at + 3);
		std::string t_like = t_opening . substr(0, t_at);
#ifdef _MACOSX
		const size_t t_end = std::min(t_expected . find(':'), t_expected . size());
#ifdef _MAC_DESKTOP
		// There a sheet of a stack that has no window is a dialog
		if (t_like . compare(0, 5, "sheet") == 0 && t_like . find("hidden") != std::string::npos)
			t_expected . insert(t_end, ", modal");
#endif
		// And a drawer finds its own place, in the server's engine too
		if (t_like . compare(0, 6, "drawer") == 0)
			t_expected . replace(0, t_end, "stays");
#endif
		EXPECT_EQ(t_expected, opened(t_like)) << t_like;
	}
}
