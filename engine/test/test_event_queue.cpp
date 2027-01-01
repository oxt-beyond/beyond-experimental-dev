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

#include "clipboard.h"
#include "currentstacks.h"
#include "eventqueue.h"
#include "field.h"
#include "graphics.h"
#include "graphics_util.h"
#include "inputstate.h"
#include "lockmessages.h"
#include "stack-window.h"
#include "stacklst.h"
#include "startup.h"
#include "util.h"

#include <string>

// Who is told what of each event in the engine's own queue (eventqueue.cpp: the web, mobile
// and Mac engines), and in which order. The stacks, cards and the menu here write down what
// they are told, and do nothing else.

namespace
{

std::string s_told;

// Whether messages are sent, but where the engine locks them
bool s_may_send = false;

void tell(const char *p_who, const std::string& p_what)
{
	s_told += std::string(p_who) + " " + p_what + "; ";
}

// OXTObject is the base of a stack, a card and anything else that can be the menu
template <class Base>
class Told : public Base
{
public:
	const char *who = "";

	void kfocus() override { tell(who, "kfocus"); }
	void kunfocus() override { tell(who, "kunfocus"); }
	Boolean kdown(OXTStringRef p_string, KeySym p_key) override { tell(who, "kdown" + key(p_string, p_key)); return True; }
	Boolean kup(OXTStringRef p_string, KeySym p_key) override { tell(who, "kup" + key(p_string, p_key)); return True; }
	Boolean mfocus(int2 x, int2 y) override { tell(who, "mfocus " + std::to_string(x) + "," + std::to_string(y)); return True; }
	void munfocus() override { tell(who, "munfocus"); }
	Boolean mdown(uint2 p_which) override { tell(who, "mdown " + std::to_string(p_which)); return True; }
	Boolean doubledown(uint2 p_which) override { tell(who, "doubledown " + std::to_string(p_which)); return True; }
	Boolean doubleup(uint2 p_which) override { tell(who, "doubleup " + std::to_string(p_which)); return True; }
	Boolean mup(uint2 p_which, bool p_release) override
	{
		tell(who, "mup " + std::to_string(p_which) + (p_release ? " released" : "") + (s_may_send && OXTMessagesAreLocked() ? " without messages" : ""));
		return True;
	}

private:
	static std::string key(OXTStringRef p_string, KeySym p_key)
	{
		OXTAutoStringRefAsUTF8String t_text;
		EXPECT_TRUE(t_text.Lock(p_string));
		char t_number[20];
		snprintf(t_number, sizeof(t_number), " %lx", (unsigned long)p_key);
		return std::string(" '") + *t_text + "'" + t_number;
	}
};

class Menu : public Told<OXTObject>
{
public:
	bool visit_self(OXTObjectVisitor *) override { return true; }
};

// A window that is where the test says
class Window_ : public OXTStackWindow
{
public:
	using OXTStackWindow::OXTStackWindow;
	OXTRectangle rect = {};
	OXTRectangle GetRect(void) const override { return rect; }
};

class StackWithWindow : public Told<OXTStack>
{
public:
	Window_ *window = new Window_(*this);
	StackWithWindow(void) { m_window . reset(window); }
};

class event_queue : public EngineWithObjects
{
protected:
	Told<OXTStack> *m_one = nil;
	Told<OXTStack> *m_two = nil;

	void SetUp() override
	{
		EngineWithObjects::SetUp();
		OXTOpenStacksInitialize();
		// (there is no script, and no window, for a message)
		OXTMessagesSetLocked(true);
		m_one = make("one", "card1");
		m_two = make("two", "card2");
		OXTDefaultStackSet(m_one);
		s_told.clear();
	}

	void TearDown() override
	{
		OXTMessagesSetLocked(true);
		told();
		OXTDefaultStackSet(nil);
		delete m_one;
		delete m_two;
		OXTOpenStacksFinalize();
		EngineWithObjects::TearDown();
	}

	template <class Stack = Told<OXTStack> >
	static Stack *make(const char *p_name, const char *p_card)
	{
		auto t_stack = new Stack;
		t_stack -> who = p_name;
		auto t_card = new Told<OXTCard>;
		t_card -> who = p_card;
		t_card -> setparent(t_stack);
		t_stack -> appendcard(t_card);
		return t_stack;
	}

	// What anyone has been told of the events since the last time
	static std::string told(void)
	{
		while (OXTEventQueueDispatch())
			;
		std::string t_told;
		t_told.swap(s_told);
		return t_told.empty() ? t_told : t_told.substr(0, t_told.size() - 2);
	}

	// The mouse goes into a stack
	static void enter(OXTStack *p_stack, int x, int y)
	{
		OXTEventQueuePostMouseFocus(p_stack, 10, true);
		OXTEventQueuePostMousePosition(p_stack, 10, 0, x, y);
		told();
	}

	static void press(OXTStack *p_stack, uint32_t p_time, OXTMousePressState p_state, int p_button = 0)
	{
		OXTEventQueuePostMousePress(p_stack, p_time, 0, p_state, p_button);
	}
};

} // namespace

TEST_F(event_queue, the_mouse_goes_in_and_out)
{
	OXTEventQueuePostMousePosition(m_one, 1, 0, 3, 4);
	EXPECT_EQ("", told()) << "the mouse is in no stack";
	OXTEventQueuePostMouseFocus(m_one, 2, true);
	EXPECT_EQ("one mfocus 0,0", told());
	OXTEventQueuePostMousePosition(m_one, 3, MS_SHIFT, 30, 40);
	EXPECT_EQ("one mfocus 30,40", told());
	EXPECT_EQ(30, OXTInputGetMouseX());
	EXPECT_EQ(40, OXTInputGetMouseY());
	EXPECT_EQ(MS_SHIFT, OXTInputGetModifiers());
	EXPECT_EQ(3u, OXTInputGetEventTime());
	OXTEventQueuePostMousePosition(m_two, 4, 0, 5, 6);
	EXPECT_EQ("", told()) << "it is in another stack";

	OXTEventQueuePostMouseFocus(m_one, 5, true);
	EXPECT_EQ("one mfocus 30,40", told()) << "it was there already";
	OXTEventQueuePostMouseFocus(m_two, 6, false);
	EXPECT_EQ("", told()) << "it was not there";
	EXPECT_EQ(m_one, OXTInputGetMouseStack());
	OXTEventQueuePostMouseFocus(m_two, 7, true);
	EXPECT_EQ("two mfocus 30,40", told());
	EXPECT_EQ(m_two, OXTInputGetMouseStack());
	OXTEventQueuePostMouseFocus(m_two, 8, false);
	EXPECT_EQ("two munfocus", told());
	EXPECT_EQ(nil, OXTInputGetMouseStack());
}

TEST_F(event_queue, a_press_is_a_click_a_double_click_or_the_next_one)
{
	enter(m_one, 30, 40);
	uint32_t t_time = 100000;
	press(m_one, t_time, kOXTMousePressStateDown);
	EXPECT_EQ("one mdown 1", told());
	EXPECT_EQ(1, OXTInputGetButtons());
	EXPECT_EQ(m_one, OXTInputGetClickStack());
	EXPECT_EQ(30, OXTInputGetClickX());
	press(m_one, t_time += 10, kOXTMousePressStateUp);
	EXPECT_EQ("one mup 1", told());
	EXPECT_EQ(0, OXTInputGetButtons());

	press(m_one, t_time += 10, kOXTMousePressStateDown);
	EXPECT_EQ("one doubledown 1", told());
	press(m_one, t_time += 10, kOXTMousePressStateUp);
	EXPECT_EQ("one doubleup 1", told());
	EXPECT_FALSE(OXTInputIsTripleClick());

	press(m_one, t_time += 10, kOXTMousePressStateDown);
	EXPECT_EQ("one mdown 1", told());
	EXPECT_TRUE(OXTInputIsTripleClick());
	press(m_one, t_time += 10, kOXTMousePressStateUp);
	EXPECT_EQ("one mup 1", told());
	press(m_one, t_time += 10, kOXTMousePressStateDown);
	EXPECT_EQ("one mdown 1", told());
	EXPECT_FALSE(OXTInputIsTripleClick());
	press(m_one, t_time += 10, kOXTMousePressStateUp);
	EXPECT_EQ("one mup 1", told());

	// Later, or somewhere else, it is a new one
	press(m_one, t_time += 100000, kOXTMousePressStateDown);
	press(m_one, t_time += 10, kOXTMousePressStateUp);
	EXPECT_EQ("one mdown 1; one mup 1", told());
	OXTEventQueuePostMousePosition(m_one, t_time += 10, 0, 130, 40);
	press(m_one, t_time += 10, kOXTMousePressStateDown);
	press(m_one, t_time += 10, kOXTMousePressStateUp);
	EXPECT_EQ("one mfocus 130,40; one mdown 1; one mup 1", told());
}

TEST_F(event_queue, buttons_have_numbers)
{
	enter(m_one, 30, 40);
	OXTEventQueuePostMousePress(m_one, 200000, MS_CONTROL, kOXTMousePressStateDown, 2);
	EXPECT_EQ("one mdown 3", told());
	EXPECT_EQ(4, OXTInputGetButtons());
	EXPECT_EQ(MS_CONTROL, OXTInputGetModifiers());
	press(m_one, 300000, kOXTMousePressStateDown, 0);
	EXPECT_EQ("one mdown 1", told());
	EXPECT_EQ(5, OXTInputGetButtons());
	press(m_one, 300001, kOXTMousePressStateUp, 2);
	EXPECT_EQ("one mup 3", told());
	EXPECT_EQ(1, OXTInputGetButtons());
	press(m_two, 300002, kOXTMousePressStateUp, 0);
	EXPECT_EQ("", told()) << "the mouse is not in it";
	EXPECT_EQ(1, OXTInputGetButtons());
}

// The system takes the mouse away while its button is down
TEST_F(event_queue, a_press_is_called_off)
{
	enter(m_one, 30, 40);
	press(m_one, 400000, kOXTMousePressStateDown);
	EXPECT_EQ("one mdown 1", told());
	s_may_send = true;
	OXTMessagesSetLocked(false);
	press(m_one, 400010, kOXTMousePressStateRelease);
	EXPECT_EQ("one mup 1 without messages", told());
	OXTMessagesSetLocked(true);
	s_may_send = false;
	EXPECT_EQ(0, OXTInputGetButtons());
	press(m_one, 400020, kOXTMousePressStateDown);
	EXPECT_EQ("one doubledown 1", told());
}

TEST_F(event_queue, the_wheel_is_keys)
{
	OXTEventQueuePostMouseWheel(m_one, 1, 0, 0, 1);
	EXPECT_EQ("", told()) << "the mouse is in no stack";
	enter(m_one, 30, 40);
	OXTEventQueuePostMouseWheel(m_one, 11, MS_SHIFT, 0, 1);
	std::string t_down = told();
	OXTEventQueuePostMouseWheel(m_one, 12, 0, 0, -3);
	std::string t_up = told();
	OXTEventQueuePostMouseWheel(m_one, 13, 0, 2, 0);
	std::string t_right = told();
	OXTEventQueuePostMouseWheel(m_one, 14, 0, -1, 0);
	std::string t_left = told();
	EXPECT_EQ("card1 kdown '' ff1d", t_down);
	EXPECT_EQ("card1 kdown '' ff1c", t_up);
	EXPECT_EQ("card1 kdown '' ff1f", t_right);
	EXPECT_EQ("card1 kdown '' ff1e", t_left);
	OXTEventQueuePostMouseWheel(m_one, 15, 0, 1, 1);
	EXPECT_EQ(t_down + "; " + t_right, told());
	OXTEventQueuePostMouseWheel(m_one, 16, 0, 0, 0);
	EXPECT_EQ("", told());
	OXTEventQueuePostMouseWheel(m_two, 17, 0, 1, 1);
	EXPECT_EQ("", told()) << "the mouse is not in it";
}

TEST_F(event_queue, a_key_goes_down_and_up)
{
	OXTEventQueuePostKeyFocus(m_two, true);
	OXTEventQueuePostKeyFocus(m_two, false);
	EXPECT_EQ("two kfocus; two kunfocus", told());

	OXTEventQueuePostKeyPress(m_one, MS_SHIFT, 'A', 'a', kOXTEventKeyStateDown);
	EXPECT_EQ("one kdown 'A' 61", told());
	EXPECT_EQ(MS_SHIFT, OXTInputGetModifiers());
	OXTEventQueuePostKeyPress(m_one, 0, 'A', 'a', kOXTEventKeyStateUp);
	EXPECT_EQ("one kup 'A' 61", told());
	EXPECT_EQ(0, OXTInputGetModifiers());
	OXTEventQueuePostKeyPress(m_two, 0, 0xE9, 0xE9, kOXTEventKeyStatePressed);
	EXPECT_EQ("two kdown '\xC3\xA9' e9; two kup '\xC3\xA9' e9", told());
	OXTEventQueuePostKeyPress(m_two, 0, 0x1F600, 0, kOXTEventKeyStatePressed);
	EXPECT_EQ("two kdown '\xF0\x9F\x98\x80' 0; two kup '\xF0\x9F\x98\x80' 0", told());
	OXTEventQueuePostKeyPress(m_two, 0, 0, 0xFF1B, kOXTEventKeyStatePressed);
	EXPECT_EQ("two kdown '' ff1b; two kup '' ff1b", told()) << "a key without a character";
}

TEST_F(event_queue, an_open_menu_is_told_first)
{
	Menu t_menu;
	t_menu.who = "menu";
	enter(m_one, 30, 40);
	OXTdispatcher -> addmenu(&t_menu);
	OXTEventQueuePostMousePosition(m_one, 500000, 0, 31, 41);
	OXTEventQueuePostMousePosition(m_two, 500001, 0, 32, 42);
	EXPECT_EQ("menu mfocus 31,41; menu mfocus 32,42", told());
	press(m_two, 500002, kOXTMousePressStateDown);
	press(m_two, 500003, kOXTMousePressStateUp);
	EXPECT_EQ("menu mdown 1; menu mup 1", told());
	OXTEventQueuePostKeyPress(m_one, 0, 'a', 'a', kOXTEventKeyStatePressed);
	EXPECT_EQ("menu kdown 'a' 61; menu kup 'a' 61", told());
	OXTEventQueuePostMouseFocus(m_two, 500004, true);
	EXPECT_EQ("menu mfocus 32,42", told());
	EXPECT_EQ(m_two, OXTInputGetMouseStack());
	OXTEventQueuePostMouseFocus(m_two, 500005, false);
	EXPECT_EQ("two munfocus", told());
	OXTEventQueuePostMousePosition(m_one, 500006, 0, 33, 43);
	EXPECT_EQ("menu mfocus 33,43", told()) << "the mouse is in no stack";
	OXTEventQueuePostMouseWheel(m_one, 500007, 0, 1, 1);
	OXTEventQueuePostKeyFocus(m_one, true);
	EXPECT_EQ("one kfocus", told());
	OXTdispatcher -> removemenu();
	OXTEventQueuePostKeyPress(m_one, 0, 'a', 'a', kOXTEventKeyStateDown);
	EXPECT_EQ("one kdown 'a' 61", told());
}

TEST_F(event_queue, a_stack_that_is_gone_is_told_nothing)
{
	enter(m_one, 30, 40);
	Told<OXTStack> *t_stack = make("three", "card3");
	OXTEventQueuePostMouseFocus(t_stack, 1, true);
	OXTEventQueuePostMousePosition(t_stack, 1, 0, 1, 2);
	press(t_stack, 1, kOXTMousePressStateDown);
	OXTEventQueuePostMouseWheel(t_stack, 1, 0, 1, 1);
	OXTEventQueuePostKeyFocus(t_stack, true);
	OXTEventQueuePostKeyPress(t_stack, 0, 'a', 'a', kOXTEventKeyStatePressed);
	OXTEventQueuePostWindowReshape(t_stack, 2);
	delete t_stack;
	EXPECT_EQ("", told());
	EXPECT_EQ(m_one, OXTInputGetMouseStack());
}

TEST_F(event_queue, a_stack_goes_where_its_window_is)
{
	StackWithWindow *t_stack = make<StackWithWindow>("three", "card3");
	t_stack -> window -> rect = OXTRectangleMake(30, 40, 500, 300);
	OXTEventQueuePostWindowReshape(t_stack, 2);
	EXPECT_EQ("", told());
	EXPECT_EQ(2, t_stack -> view_getbackingscale());
	EXPECT_TRUE(OXTU_equal_rect(OXTRectangleMake(30, 40, 500, 300), t_stack -> view_getrect()));
	EXPECT_TRUE(OXTU_equal_rect(OXTRectangleMake(30, 40, 500, 300), t_stack -> view_getstackviewport()));

	// Of several that wait the last counts
	t_stack -> window -> rect = OXTRectangleMake(0, 0, 200, 100);
	OXTEventQueuePostWindowReshape(t_stack, 2);
	OXTEventQueuePostWindowReshape(t_stack, 1);
	EXPECT_EQ("", told());
	EXPECT_EQ(1, t_stack -> view_getbackingscale());
	EXPECT_TRUE(OXTU_equal_rect(OXTRectangleMake(0, 0, 200, 100), t_stack -> view_getstackviewport()));
	delete t_stack;
}

TEST_F(event_queue, text_is_composed_in_a_field_only)
{
	const uint16_t t_text[] = { 'a', 'b' };
	OXTEventQueuePostImeCompose(m_one, true, 0, t_text, 2);
	OXTEventQueuePostImeCompose(m_one, false, 0, nil, 0);
	EXPECT_EQ("", told());
}

// An input method writes into the field that has the caret, and what it has begun changes until it ends
TEST_F(event_queue, text_is_composed_where_the_caret_is)
{
	// (A field is laid out in the system's fonts, which on Windows are the screen's unless there are
	// no windows. What is selected is nobody else's business then either)
	const bool t_has_ui = OXTStartupHasUI();
	OXTStartupSetHasUI(false);
	ASSERT_TRUE(OXTSInitialize());
	OXTGraphicsInitialize();
	OXTClipboard::OpenSystemClipboards();

	m_one -> setparent(OXTdispatcher);
	OXTField *t_field = new OXTField;
	t_field -> setparent(m_one -> getcard());
	t_field -> setrect(OXTRectangleMake(10, 10, 200, 100));
	t_field -> settext(0, OXTSTR("one"), False);
	t_field -> open();
	t_field -> kfocus();
	ASSERT_EQ(t_field, OXTField::getactive());
	t_field -> seltext(3, 3, True);

	auto t_text = [&](bool p_enabled, uint32_t p_offset, const std::u16string& p_chars)
	{
		OXTEventQueuePostImeCompose(m_one, p_enabled, p_offset, (const uint16_t *)p_chars.data(), p_chars.size());
		told();
		OXTAutoStringRef t_in_field;
		EXPECT_TRUE(t_field -> exportasplaintext(uint32_t(0), 0, INT32_MAX, &t_in_field));
		OXTAutoStringRefAsUTF8String t_utf8;
		EXPECT_TRUE(t_utf8.Lock(*t_in_field));
		findex_t t_start, t_end;
		t_field -> selectedmark(False, t_start, t_end, False);
		return std::string(*t_utf8) + " " + std::to_string(t_start) + "-" + std::to_string(t_end);
	};
	EXPECT_EQ("onek 4-4", t_text(true, 1, u"k"));
	EXPECT_EQ("oneka 5-5", t_text(true, 1, u"ka"));
	EXPECT_EQ("one\xE3\x81\x8B\xE3\x81\x8D 5-5", t_text(true, 2, u"\u304B\u304D"));
	EXPECT_EQ("one\xE6\x9F\xBF 4-4", t_text(false, 1, u"\u67FF"));
	EXPECT_EQ("one\xE6\x9F\xBF! 5-5", t_text(false, 0, u"!"));

	t_field -> kunfocus();
	EXPECT_EQ(nullptr, OXTField::getactive());
	EXPECT_EQ("one\xE6\x9F\xBF! 0-0", t_text(true, 1, u"x"));
	t_field -> close();
	delete t_field;
	OXTClipboard::CloseSystemClipboards();
	OXTdispatcher -> flushfonts();
	OXTGraphicsFinalize();
	OXTSFinalize();
	OXTStartupSetHasUI(t_has_ui);
}

TEST_F(event_queue, an_event_of_its_own_is_dispatched_once)
{
	struct Own : public OXTCustomEvent
	{
		const char *what;
		Own(const char *p_what) : what(p_what) {}
		void Destroy(void) override { tell("own", std::string("destroy ") + what); delete this; }
		void Dispatch(void) override { tell("own", std::string("dispatch ") + what); }
	};
	OXTEventQueuePostKeyFocus(m_one, true);
	OXTEventQueuePostCustom(new Own("last"));
	OXTEventQueuePostCustomAtFront(new Own("first"));
	EXPECT_EQ("own dispatch first; own destroy first; one kfocus; own dispatch last; own destroy last", told());
}
