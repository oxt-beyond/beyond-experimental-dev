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

#include "button.h"
#include "currentstacks.h"
#include "exec.h"
#include "image.h"
#include "lockmessages.h"
#include "native-layer.h"
#include "object-host.h"
#include "parentscript.h"
#include "toolstate.h"

// What the base of all objects asks of the rest of the engine (object-host.h), and what it does
// with the answers. The engine's own answers are in the script tests (tests/lcs/core/engine/
// behaviors-by-text.livecodescript); here a test gives its own.

namespace
{

// A layer that keeps a view and does nothing with it. It counts itself
class TestLayer : public OXTNativeLayer
{
public:
	static int count;

	TestLayer(OXTObject *p_object, void *p_view)
		: m_view(p_view)
	{
		m_object = p_object;
		count += 1;
	}

	~TestLayer(void) override
	{
		count -= 1;
	}

	bool GetNativeView(void *&r_view) override
	{
		r_view = m_view;
		return true;
	}

protected:
	void doAttach(void) override {}
	void doDetach(void) override {}
	bool doPaint(OXTGContextRef p_context) override { return false; }
	void doSetVisible(bool p_visible) override {}
	void doSetGeometry(const OXTRectangle& p_rect) override {}
	void doSetViewportGeometry(const OXTRectangle& p_rect) override {}
	void doRelayer(void) override {}

private:
	void *m_view;
};

int TestLayer::count = 0;

class TestHost : public OXTObjectHost
{
public:
	OXTObject *object = nil;
	OXTObject *image = nil;
	OXTAutoStringRef asked;
	OXTStack *asked_from = nil;
	int patterns = 0;
	OXTObject *layer_for = nil;
	bool layers = true;
	OXTObject *made = nil;
	int mark = 0;
	int menubars = 0;
	OXTStack *menubar_of = nil;
	OXTStack *card_of = nil;
	uint4 card_from = 0;
	uint4 card_to = 0;

	bool FindObject(OXTExecContext& ctxt, OXTStringRef p_text, OXTObject*& r_object) override
	{
		asked . Reset();
		asked = p_text;
		if (object == nil)
			return false;
		r_object = object;
		return true;
	}

	OXTStack *FindStack(OXTStack *p_from, OXTNameRef p_name) override
	{
		return nil;
	}

	OXTObject *FindImage(OXTStack *p_from, OXTNameRef p_name) override
	{
		asked_from = p_from;
		asked . Reset();
		asked = OXTNameGetString(p_name);
		return image;
	}

	OXTObject *CreateObject(uint1 p_type) override
	{
		mark = p_type;
		return made;
	}

	bool CreatePattern(OXTImage *p_image, OXTPatternRef& r_pattern) override
	{
		patterns += 1;
		r_pattern = nil;
		return false;
	}

	void WaitForPlayers(double p_seconds) override
	{
	}

	OXTNativeLayer *CreateNativeLayer(OXTObject *p_object, void *p_view) override
	{
		layer_for = p_object;
		return layers ? new TestLayer(p_object, p_view) : nil;
	}

	void UpdateMenubar(OXTStack *p_stack) override
	{
		menubars += 1;
		menubar_of = p_stack;
	}

	void CardGetsId(OXTStack *p_stack, uint4 p_from, uint4 p_to) override
	{
		card_of = p_stack;
		card_from = p_from;
		card_to = p_to;
	}
};

class object_host : public EngineWithObjects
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
		m_button = make_button(1001);
		m_behavior = make_button(1002);
		OXTObjectSetHost(&m_host);
	}

	void TearDown() override
	{
		OXTEngineConnectObjects();
		EngineWithObjects::TearDown();
	}

	OXTButton *make_button(uint32_t p_id)
	{
		OXTButton *t_button = new OXTButton;
		t_button -> setparent(m_stack -> getcards());
		t_button -> setid(p_id);
		m_stack -> appendcontrol(t_button);
		m_stack -> getcards() -> newcontrol(t_button, False);
		return t_button;
	}

	TestHost m_host;
	OXTStack *m_stack = nil;
	OXTButton *m_button = nil;
	OXTButton *m_behavior = nil;
};

}

TEST_F(object_host, a_behavior_is_the_object_that_the_text_names)
{
	m_host . object = m_behavior;
	OXTExecContext ctxt(m_button, nil, nil);
	m_button -> SetParentScript(ctxt, OXTSTR("that one"));
	EXPECT_FALSE(ctxt . HasError());
	EXPECT_TRUE(OXTStringIsEqualTo(*m_host . asked, OXTSTR("that one"), kOXTStringOptionCompareExact));
	ASSERT_NE(nullptr, m_button -> getparentscript());
	EXPECT_EQ(m_behavior, m_button -> getparentscript() -> GetObject());

	// Empty takes it away, without asking for an object
	m_host . asked . Reset();
	m_button -> SetParentScript(ctxt, kOXTEmptyString);
	EXPECT_FALSE(ctxt . HasError());
	EXPECT_EQ(nullptr, m_button -> getparentscript());
	EXPECT_EQ(nullptr, *m_host . asked);
}

TEST_F(object_host, a_text_that_names_nothing_is_an_error_where_there_is_a_behavior)
{
	// (Without one nothing is said, as ever)
	OXTExecContext t_quiet(m_button, nil, nil);
	m_button -> SetParentScript(t_quiet, OXTSTR("nothing"));
	EXPECT_FALSE(t_quiet . HasError());

	m_host . object = m_behavior;
	OXTExecContext t_set(m_button, nil, nil);
	m_button -> SetParentScript(t_set, OXTSTR("that one"));
	ASSERT_NE(nullptr, m_button -> getparentscript());

	m_host . object = nil;
	OXTExecContext t_bad(m_button, nil, nil);
	m_button -> SetParentScript(t_bad, OXTSTR("nothing"));
	EXPECT_TRUE(t_bad . HasError());
	EXPECT_NE(nullptr, m_button -> getparentscript()) << "the behavior stays";

	m_button -> SetParentScript(t_set, kOXTEmptyString);
}

TEST_F(object_host, an_image_that_is_not_near_is_asked_for)
{
	EXPECT_EQ(nullptr, m_button -> resolveimagename(OXTSTR("Leaf")));
	EXPECT_EQ(m_stack, m_host . asked_from);
	EXPECT_TRUE(OXTStringIsEqualTo(*m_host . asked, OXTSTR("Leaf"), kOXTStringOptionCompareExact));

	OXTImage *t_image = new OXTImage;
	m_host . image = t_image;
	EXPECT_EQ(t_image, m_button -> resolveimagename(OXTSTR("Leaf")));
	m_host . image = nil;
	delete t_image;
}

TEST_F(object_host, a_view_of_the_systems_own_is_kept_by_the_layer_it_is_given)
{
	int t_first, t_second;
	void *t_view = nil;
	EXPECT_FALSE(m_button -> GetNativeView(t_view));

	EXPECT_TRUE(m_button -> SetNativeView(&t_first));
	EXPECT_EQ(m_button, m_host . layer_for);
	EXPECT_TRUE(m_button -> GetNativeView(t_view));
	EXPECT_EQ(&t_first, t_view);
	EXPECT_EQ(1, TestLayer::count);

	// Another takes its place
	EXPECT_TRUE(m_button -> SetNativeView(&t_second));
	EXPECT_TRUE(m_button -> GetNativeView(t_view));
	EXPECT_EQ(&t_second, t_view);
	EXPECT_EQ(1, TestLayer::count);

	// Where there cannot be a layer the one before stays
	m_host . layers = false;
	EXPECT_FALSE(m_button -> SetNativeView(&t_first));
	EXPECT_TRUE(m_button -> GetNativeView(t_view));
	EXPECT_EQ(&t_second, t_view);

	// None is asked for to take it away
	m_host . layer_for = nil;
	EXPECT_TRUE(m_button -> SetNativeView(nil));
	EXPECT_EQ(nullptr, m_host . layer_for);
	EXPECT_FALSE(m_button -> GetNativeView(t_view));
	EXPECT_EQ(0, TestLayer::count);
}

TEST_F(object_host, only_a_control_goes_to_a_layer)
{
	OXTCard *t_card = m_stack -> getcards();
	EXPECT_FALSE(static_cast<OXTObject *>(m_stack) -> setlayer(t_card, 1));
	EXPECT_FALSE(static_cast<OXTObject *>(t_card) -> setlayer(t_card, 1));

	// (and that one while its card is open)
	EXPECT_FALSE(static_cast<OXTObject *>(m_button) -> setlayer(t_card, 1));
}

TEST_F(object_host, a_card_that_gets_another_id_says_so)
{
	// (no script is told of it)
	OXTMessagesLocked t_locked;
	OXTCard *t_card = m_stack -> getcards();
	uint32_t t_from = t_card -> getid();
	OXTExecContext ctxt(t_card, nil, nil);
	t_card -> SetId(ctxt, t_from + 5000);
	EXPECT_FALSE(ctxt . HasError());
	EXPECT_EQ(t_from + 5000, t_card -> getid());
	EXPECT_EQ(m_stack, m_host . card_of);
	EXPECT_EQ(t_from, m_host . card_from);
	EXPECT_EQ(t_from + 5000, m_host . card_to);

	// (Nothing is kept with the id of a control)
	m_host . card_of = nil;
	m_button -> SetId(ctxt, t_from + 5001);
	EXPECT_FALSE(ctxt . HasError());
	EXPECT_EQ(t_from + 5001, m_button -> getid());
	EXPECT_EQ(nullptr, m_host . card_of);
}

TEST_F(object_host, an_object_that_is_read_is_of_the_kind_that_its_mark_says)
{
	m_button -> setname_cstring("written");
	OXTAutoDataRef t_data;
	OXTObject::pickle(m_button, 0, &t_data);
	ASSERT_NE(nullptr, *t_data);

	m_host . made = new OXTButton;
	OXTObject *t_read = OXTObject::unpickle(*t_data, m_stack);
	EXPECT_EQ(OT_BUTTON, m_host . mark);
	EXPECT_EQ(m_host . made, t_read);
	EXPECT_TRUE(t_read != nil && t_read -> hasname(OXTNAME("written")));
	delete t_read;

	// Nothing is read where there is no such kind
	m_host . made = nil;
	EXPECT_EQ(nullptr, OXTObject::unpickle(*t_data, m_stack));
}

namespace
{

// How often each stack was told that the tool is another one
struct Told
{
	int times = 0;
	OXTStack *stack = nil;
};

void count_tools(void *p_context, OXTStack *p_stack, OXTStackAttachmentEvent p_event)
{
	Told& t_told = *static_cast<Told *>(p_context);
	if (p_event == kOXTStackAttachmentEventToolChanged)
		t_told . times += 1;
	t_told . stack = p_stack;
}

} // namespace

TEST_F(object_host, another_tool_is_told_to_every_stack_and_may_change_the_menu_bar)
{
	OXTMessagesLocked t_locked;
	OXTStack *t_other = make_stack();
	t_other -> setparent(OXTdispatcher);
	t_other -> setname_cstring("Other");
	t_other -> appendcard(make_card(t_other, "b"));
	OXTdispatcher -> appendstack(t_other);

	// (On macOS and Windows the template player hears of it as well, and its stack is this one)
	OXTDefaultStackSet(m_stack);

	Told t_first, t_second;
	EXPECT_TRUE(m_stack -> attach(&t_first, count_tools));
	EXPECT_TRUE(m_stack -> attach(&t_first, count_tools)) << "once is enough";
	EXPECT_TRUE(t_other -> attach(&t_second, count_tools));

	// No stack is on top, so there is no menu bar to change
	OXTExecContext ctxt(m_stack, nil, nil);
	OXTTopStackSet(nil);
	OXTToolsChoose(ctxt, kOXTEmptyString, T_POINTER);
	EXPECT_EQ(T_POINTER, OXTToolsGetCurrent());
	EXPECT_EQ(0, m_host . menubars);
	EXPECT_EQ(1, t_first . times);
	EXPECT_EQ(m_stack, t_first . stack);
	EXPECT_EQ(1, t_second . times);
	EXPECT_EQ(t_other, t_second . stack);

	// The same tool again is no change
	OXTToolsChoose(ctxt, kOXTEmptyString, T_POINTER);
	EXPECT_EQ(1, t_first . times);

	OXTTopStackSet(t_other);
	m_stack -> detach(&t_first, count_tools);
	OXTToolsChoose(ctxt, kOXTEmptyString, T_BROWSE);
	EXPECT_EQ(T_BROWSE, OXTToolsGetCurrent());
	EXPECT_EQ(1, m_host . menubars);
	EXPECT_EQ(t_other, m_host . menubar_of);
	EXPECT_EQ(1, t_first . times);
	EXPECT_EQ(2, t_second . times);

	OXTTopStackSet(nil);
	OXTDefaultStackSet(nil);
	t_other -> detach(&t_second, count_tools);
}
