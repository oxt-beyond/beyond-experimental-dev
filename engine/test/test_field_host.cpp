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

#include "engine_with_objects.h"

#include "exec.h"
#include "field.h"
#include "field-host.h"
#include "graphics.h"
#include "graphics_util.h"
#include "line.h"
#include "lockmessages.h"
#include "paragraf.h"
#include "startup.h"

#include <functional>
#include <string>
#include <vector>

// What a field asks of the rest of the engine besides what all controls do (field-host.h). The
// engine's own answers are in the script tests (tests/lcs/core/field and tests/screen); here a
// test gives its own.

namespace
{

class TestHost : public OXTFieldHost
{
public:
	int pastes = 0;
	int beams = 0;
	bool beam = false;
	int input_methods = 0;
	bool input_method = false;
	int cleared = 0;
	OXTStack *stack = nil;
	OXTCard *card = nil;

	void Paste(void) override
	{
		pastes += 1;
	}

	void KeepImage(OXTImage *p_image, OXTField *p_field) override
	{
	}

	void DrawImage(OXTImage *p_image, OXTDC *p_dc, int2 p_x, int2 p_y) override
	{
	}

	void SetCursor(OXTStack *p_stack, OXTCursorRef p_cursor) override
	{
		stack = p_stack;
	}

	void SetIBeam(OXTStack *p_stack, bool p_over_text) override
	{
		beams += 1;
		stack = p_stack;
		beam = p_over_text;
	}

	void SetInputMethod(OXTStack *p_stack, bool p_active) override
	{
		input_methods += 1;
		stack = p_stack;
		input_method = p_active;
	}

	void ClearInputMethod(OXTStack *p_stack) override
	{
		cleared += 1;
		stack = p_stack;
	}

	void ClearKeyFocus(OXTCard *p_card) override
	{
		card = p_card;
	}
};

class field_host : public EngineWithObjects
{
protected:
	void SetUp() override
	{
		EngineWithObjects::SetUp();
		// (no script is told of what is made here)
		OXTMessagesLocked t_locked;
		m_stack = make_stack();
		m_stack -> setparent(OXTdispatcher);
		m_stack -> setname_cstring("Host");
		m_stack -> appendcard(make_card(m_stack, "a"));
		OXTdispatcher -> appendstack(m_stack);
		m_field = new OXTField;
		m_field -> setparent(m_stack -> getcards());
		m_field -> setid(1001);
		m_stack -> appendcontrol(m_field);
		m_stack -> getcards() -> newcontrol(m_field, False);
		OXTFieldSetHost(&m_host);
	}

	void TearDown() override
	{
		OXTEngineConnectFields();
		EngineWithObjects::TearDown();
	}

	TestHost m_host;
	OXTStack *m_stack = nil;
	OXTField *m_field = nil;
};

}

TEST_F(field_host, the_keys_that_paste_leave_it_to_the_engine)
{
	m_field -> fpaste(FT_PASTE, kOXTEmptyString, 0);
	EXPECT_EQ(1, m_host . pastes);
}

TEST_F(field_host, a_field_that_is_locked_while_it_has_the_keyboard_needs_no_input_method)
{
	OXTExecContext ctxt(m_field, nil, nil);

	// Not one without the keyboard
	m_field -> SetLockText(ctxt, true);
	m_field -> SetLockText(ctxt, false);
	EXPECT_EQ(0, m_host . input_methods);

	m_field -> setstate(True, CS_KFOCUSED);
	m_field -> SetLockText(ctxt, true);
	EXPECT_EQ(1, m_host . input_methods);
	EXPECT_EQ(m_stack, m_host . stack);
	EXPECT_FALSE(m_host . input_method);
	m_field -> SetLockText(ctxt, true);
	EXPECT_EQ(1, m_host . input_methods) << "nothing changed";
	m_field -> SetLockText(ctxt, false);
	EXPECT_EQ(2, m_host . input_methods);
	EXPECT_TRUE(m_host . input_method);
	EXPECT_EQ(nullptr, m_host . card) << "it keeps the keyboard";
	m_field -> setstate(False, CS_KFOCUSED);
}

TEST_F(field_host, a_field_that_is_out_of_the_tab_order_gives_the_keyboard_up)
{
	OXTExecContext ctxt(m_field, nil, nil);
	m_field -> setstate(True, CS_KFOCUSED);
	m_field -> SetTraversalOn(ctxt, false);
	EXPECT_EQ(m_stack -> getcards(), m_host . card);
	m_field -> setstate(False, CS_KFOCUSED);

	m_host . card = nil;
	m_field -> SetTraversalOn(ctxt, true);
	EXPECT_EQ(nullptr, m_host . card);
}

TEST_F(field_host, the_beam_goes_when_the_text_can_no_longer_be_edited)
{
	OXTExecContext ctxt(m_field, nil, nil);
	m_field -> setstate(True, CS_IBEAM);
	m_field -> SetLockText(ctxt, true);
	EXPECT_EQ(1, m_host . beams);
	EXPECT_FALSE(m_host . beam);
	EXPECT_EQ(m_stack, m_host . stack);
	EXPECT_FALSE(m_field -> getstate(CS_IBEAM));
	m_field -> SetLockText(ctxt, false);
	EXPECT_EQ(1, m_host . beams) << "it comes back when the pointer moves";
}

TEST_F(field_host, what_an_input_method_has_begun_is_given_up_only_when_the_field_says_so)
{
	// (nothing has begun)
	m_field -> stopcomposition(False, True);
	EXPECT_EQ(0, m_host . cleared);

	// The input method has ended it itself
	m_field -> startcomposition();
	m_field -> stopcomposition(False, False);
	EXPECT_EQ(0, m_host . cleared);

	// The field has: it loses the keyboard, or the caret goes elsewhere
	m_field -> startcomposition();
	m_field -> stopcomposition(False, True);
	EXPECT_EQ(1, m_host . cleared);
	EXPECT_EQ(m_stack, m_host . stack);
	m_field -> stopcomposition(False, True);
	EXPECT_EQ(1, m_host . cleared);
}

// Where an input method shows what it offers: at the first line of the range that it asks
// for, which is often the place where one writes, behind the last letter
TEST_F(field_host, a_range_has_the_place_of_its_first_line)
{
	// The field is laid out in the system's fonts, which on Windows are the screen's unless
	// there are no windows
	const bool t_has_ui = OXTStartupHasUI();
	OXTStartupSetHasUI(false);
	ASSERT_TRUE(OXTSInitialize());
	OXTGraphicsInitialize();

	OXTMessagesLocked t_locked;
	m_field -> setrect(OXTRectangleMake(10, 10, 200, 100));
	m_field -> settext(0, OXTSTR("alpha\n\nbeta"), False);
	m_field -> open();

	int32_t si, ei;
	auto t_place = [&](int32_t p_start, int32_t p_end)
	{
		si = p_start;
		ei = p_end;
		return m_field -> firstRectForCharacterRange(si, ei);
	};

	OXTRectangle t_first = t_place(0, 1);
	EXPECT_GT(t_first . width, 0);
	EXPECT_GT(t_first . height, 0);

	// In a line it is where these letters are
	OXTRectangle t_last = t_place(4, 5);
	EXPECT_EQ(4, si);
	EXPECT_EQ(5, ei);
	EXPECT_GT(t_last . x, t_first . x);
	EXPECT_GT(t_last . width, 0);
	EXPECT_EQ(t_first . y, t_last . y);
	EXPECT_EQ(t_first . height, t_last . height);

	// Behind the last letter it is where that ends
	OXTRectangle t_end = t_place(5, 5);
	EXPECT_EQ(5, si);
	EXPECT_EQ(5, ei);
	EXPECT_NEAR(t_last . x + t_last . width, t_end . x, 1);
	EXPECT_EQ(t_first . y, t_end . y);
	EXPECT_EQ(0, t_end . width);
	EXPECT_EQ(t_first . height, t_end . height);

	// A line with nothing in it begins where the others begin
	OXTRectangle t_empty = t_place(6, 6);
	EXPECT_EQ(6, si);
	EXPECT_EQ(6, ei);
	EXPECT_EQ(t_first . x, t_empty . x);
	EXPECT_GT(t_empty . y, t_first . y);
	EXPECT_EQ(0, t_empty . width);
	EXPECT_GT(t_empty . height, 0);

	// Of a range of several lines it is the first
	OXTRectangle t_rest = t_place(2, 11);
	EXPECT_EQ(2, si);
	EXPECT_EQ(5, ei);
	EXPECT_EQ(t_first . y, t_rest . y);
	EXPECT_NEAR(t_end . x, t_rest . x + t_rest . width, 1);
	EXPECT_EQ(t_first . height, t_rest . height);

	// Letters of a later line, by their place in the whole text
	OXTRectangle t_later = t_place(7, 8);
	EXPECT_EQ(7, si);
	EXPECT_EQ(8, ei);
	EXPECT_EQ(t_first . x, t_later . x);
	EXPECT_GT(t_later . y, t_empty . y);

	m_field -> close();
	OXTdispatcher -> flushfonts();
	OXTGraphicsFinalize();
	OXTSFinalize();
	OXTStartupSetHasUI(t_has_ui);
}

// When there was no memory for the lines of all of a long text, the paragraphs after those that
// got some have none. What asks one of them for a place in it gets the same answer as ever
TEST_F(field_host, a_paragraph_without_lines_gets_them_when_it_is_asked)
{
	const bool t_has_ui = OXTStartupHasUI();
	OXTStartupSetHasUI(false);
	ASSERT_TRUE(OXTSInitialize());
	OXTGraphicsInitialize();

	OXTMessagesLocked t_locked;
	m_field -> setrect(OXTRectangleMake(10, 10, 120, 100));
	m_field -> settext(0, OXTSTR("alpha beta gamma delta epsilon zeta\neta theta iota kappa lambda mu\n\nnu"), False);
	m_field -> open();

	OXTParagraph *t_paragraph = m_field -> getparagraphs() -> next();
	const uint2 t_height = m_field -> getfixedheight();
	ASSERT_GT(t_paragraph -> countlines(), 1u);

	auto t_number_of = [&](OXTLine *p_line)
	{
		uindex_t t_number = 0;
		for (OXTLine *t_line = t_paragraph -> getlines(); p_line != nil && t_line != p_line; t_line = t_line -> next())
			t_number++;
		return p_line == nil ? std::string("none") : std::to_string(t_number);
	};
	const std::vector<std::function<std::string()>> t_questions =
	{
		[&]()
		{
			int32_t si = 50, ei = 52;
			OXTRectangle t_rect = m_field -> firstRectForCharacterRange(si, ei);
			return std::to_string(t_rect . x) + "," + std::to_string(t_rect . y) + "," +
				std::to_string(t_rect . width) + "," + std::to_string(t_rect . height);
		},
		[&]()
		{
			coord_t x = 0, y = 0;
			t_paragraph -> indextoloc(20, t_height, x, y);
			return std::to_string(x) + "," + std::to_string(y);
		},
		[&]() { return std::to_string(t_paragraph -> getyextent(20, t_height)); },
		[&]()
		{
			findex_t si = 0, ei = 0;
			t_paragraph -> getclickindex(40, t_height + 2, t_height, si, ei, True, False);
			return std::to_string(si) + "-" + std::to_string(ei);
		},
		[&]() { return std::to_string(t_paragraph -> getdirtyheight(t_height)); },
		[&]()
		{
			uint2 t_left = t_height + 3;
			OXTLine *t_line = nil;
			bool t_fits = t_paragraph -> pageheight(t_height, t_left, t_line);
			return std::to_string(t_fits) + " " + std::to_string(t_left) + " " + t_number_of(t_line);
		},
		[&]()
		{
			uint2 t_left = t_height + 3;
			uint4 t_end = 0;
			OXTLine *t_line = nil;
			bool t_fits = t_paragraph -> pagerange(t_height, t_left, t_end, t_line);
			return std::to_string(t_fits) + " " + std::to_string(t_left) + " " + std::to_string(t_end) + " " +
				t_number_of(t_line);
		},
		[&]() { m_field -> recompute(); return std::to_string(t_paragraph -> countlines()); },
	};
	for (size_t i = 0; i < t_questions . size(); i++)
	{
		const std::string t_answer = t_questions[i]();
		OXTParagraph *t_each = t_paragraph;
		do
		{
			t_each -> leavewithoutlines();
			EXPECT_EQ(nullptr, t_each -> getlines());
			EXPECT_EQ(0u, t_each -> countlines());
			t_each = t_each -> next();
		}
		while (t_each != m_field -> getparagraphs());
		EXPECT_EQ(t_answer, t_questions[i]()) << i;
		EXPECT_NE(nullptr, t_paragraph -> getlines()) << i;
		m_field -> recompute();
	}

	m_field -> close();
	OXTdispatcher -> flushfonts();
	OXTGraphicsFinalize();
	OXTSFinalize();
	OXTStartupSetHasUI(t_has_ui);
}
