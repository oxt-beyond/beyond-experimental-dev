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

#ifdef _LINUX_DESKTOP
#include "lnxprefix.h"
#endif

#include "engine_with_objects.h"

#include "lockmessages.h"
#include "stack-window.h"
#include "util.h"

#include <memory>
#include <string>

// What a stack asks its window for (stack-window.h), and when. The window here only writes
// that down, so that these are the same on every system and need no screen.

namespace
{

class NotedWindow : public OXTStackWindow
{
public:
	NotedWindow(OXTStack& p_stack, std::shared_ptr<std::string> x_log)
		: OXTStackWindow(p_stack), m_log(x_log)
	{
	}

	void Make(void) override
	{
		// (Nobody looks into this one)
		static uintptr_t s_last = 0x1000;
		*m_log += "make ";
		m_handle = (Window)(s_last += 0x10);
	}

	void Take(OXTStackWindow& x_other) override
	{
		*m_log += "take ";
		OXTStackWindow::Take(x_other);
	}

	void Attach(void) override
	{
		*m_log += Exists() ? "attach " : "attach-none ";
	}

	void Detach(void) override
	{
		*m_log += Exists() ? "detach " : "detach-none ";
		OXTStackWindow::Detach();
	}

	void UpdateStyle(void) override { *m_log += "style "; }
	void UpdateSizeLimits(void) override { *m_log += "limits "; }
	void SetEnabled(bool p_enabled) override { *m_log += p_enabled ? "enable " : "disable "; }

	void SetRect(const OXTRectangle& p_rect) override
	{
		*m_log += "rect(" + std::to_string(p_rect . x) + "," + std::to_string(p_rect . y) + "," +
			std::to_string(p_rect . width) + "," + std::to_string(p_rect . height) + ") ";
	}

	void SetOpacity(uint8_t p_opacity) override { *m_log += "opacity(" + std::to_string(p_opacity) + ") "; }

protected:
	void DoOpen(bool p_override) override { *m_log += p_override ? "open-menu " : "open "; }
	void DoClose(void) override { *m_log += "close "; }
	void DoRaise(void) override { *m_log += "raise "; }
	void DoIconify(void) override { *m_log += "iconify "; }
	void DoUniconify(void) override { *m_log += "uniconify "; }
	void DoSetCursor(OXTCursorRef p_cursor) override { *m_log += p_cursor != nil ? "cursor " : "no-cursor "; }
	void DoTakeKeyboard(void) override { *m_log += "keyboard "; }
	void DoDestroy(void) override { *m_log += "destroy "; }

	void DoSetTitle(OXTStringRef p_title) override
	{
		OXTAutoStringRefAsUTF8String t_title;
		/* UNCHECKED */ t_title . Lock(p_title);
		*m_log += "title(" + std::string(*t_title) + ") ";
	}

	void ShapeChanged(void) override { *m_log += "shape "; }
	void FreeShapeHandle(OXTWindowShape& x_shape) override { *m_log += "no-shape(" + std::to_string(x_shape . width) + ") "; }

private:
	// (The stack forgets its own before its window goes)
	std::shared_ptr<std::string> m_log;
};

class StackWithNotedWindow : public OXTStack
{
public:
	StackWithNotedWindow(void)
	{
		m_window . reset(new NotedWindow(*this, m_log));
	}

	// What was asked for since the last time
	std::string asked_for(void)
	{
		std::string t_log;
		t_log . swap(*m_log);
		if (!t_log . empty())
			t_log . pop_back();
		return t_log;
	}

	std::shared_ptr<std::string> m_log = std::make_shared<std::string>();
};

class StackWindows : public EngineWithObjects
{
protected:
	OXTMessagesLocked *m_locked = nullptr;

	void SetUp() override
	{
		EngineWithObjects::SetUp();
		m_locked = new OXTMessagesLocked;
	}

	void TearDown() override
	{
		delete m_locked;
		EngineWithObjects::TearDown();
	}

	static OXTWindowShape *make_shape(int32_t p_width)
	{
		OXTWindowShape *t_shape = nullptr;
		/* UNCHECKED */ OXTMemoryNew(t_shape);
		t_shape -> width = p_width;
		t_shape -> height = 10;
		return t_shape;
	}
};

} // anonymous namespace

TEST_F(StackWindows, ASystemWithoutWindows)
{
	OXTStack *t_stack = make_stack();
	OXTStackWindow t_window(*t_stack);
	t_stack -> setrect(OXTU_make_rect(10, 20, 300, 200));

	t_window . Make();
	t_window . Attach();
	EXPECT_FALSE(t_window . Exists());
	EXPECT_EQ(nullptr, t_window . GetHandle());

	// (It answers all of them, and nothing happens)
	t_window . UpdateStyle();
	t_window . UpdateSizeLimits();
	t_window . UpdateModifiedMark();
	t_window . UpdateIgnoresMouse();
	t_window . UpdateDocumentFilename();
	t_window . SetEnabled(false);
	t_window . Open(false);
	t_window . Raise();
	t_window . Iconify();
	t_window . Uniconify();
	t_window . SetTitle(kOXTEmptyString);
	t_window . SetCursor(nil);
	t_window . TakeKeyboard();
	t_window . Close();
	t_window . SetRect(OXTU_make_rect(1, 2, 3, 4));
	EXPECT_TRUE(OXTU_equal_rect(kOXTEmptyRectangle, t_window . GetRect()));
	t_window . SetOpacity(100);
	t_window . Draw(nil);
	t_window . PrepareForEffect(OXTU_make_rect(0, 0, 10, 10));
	EXPECT_FALSE(t_window . IsEmptyWhenResized());

	OXTGAffineTransform t_transform = OXTGAffineTransformMakeIdentity();
	EXPECT_TRUE(OXTU_equal_rect(t_stack -> getrect(), t_window . GetRectWithFrame(t_transform)));

	t_window . Detach();
	t_window . Destroy();
	delete t_stack;
}

// One is made when the stack needs it, and that once. It is gone with the stack
TEST_F(StackWindows, MadeAndDestroyed)
{
	StackWithNotedWindow *t_stack = new StackWithNotedWindow;
	EXPECT_FALSE(t_stack -> haswindow());
	EXPECT_EQ("", t_stack -> asked_for());

	EXPECT_TRUE(t_stack -> createwindow());
	EXPECT_EQ("make attach", t_stack -> asked_for());
	EXPECT_TRUE(t_stack -> haswindow());
	EXPECT_NE(nullptr, t_stack -> getwindowalways());
	// (the stack is closed)
	EXPECT_EQ(nullptr, t_stack -> getwindow());

	EXPECT_TRUE(t_stack -> createwindow());
	EXPECT_EQ("", t_stack -> asked_for());

	t_stack -> stop_externals();
	EXPECT_EQ("detach", t_stack -> asked_for());
	t_stack -> destroywindow();
	EXPECT_EQ("destroy", t_stack -> asked_for());
	EXPECT_FALSE(t_stack -> haswindow());
	t_stack -> destroywindow();
	EXPECT_EQ("", t_stack -> asked_for());

	EXPECT_TRUE(t_stack -> createwindow());
	EXPECT_EQ("make attach", t_stack -> asked_for());
	delete t_stack;
}

// A closed stack keeps its window, unless that has to be made in another way
TEST_F(StackWindows, MadeAnewWhenTheStackOpens)
{
	StackWithNotedWindow *t_stack = new StackWithNotedWindow;
	t_stack -> remakewindow();
	EXPECT_EQ("", t_stack -> asked_for());

	EXPECT_TRUE(t_stack -> createwindow());
	t_stack -> asked_for();
	t_stack -> remakewindow();
	EXPECT_EQ("detach destroy", t_stack -> asked_for());
	EXPECT_FALSE(t_stack -> haswindow());
	delete t_stack;
}

// "go stack b in window of a"
TEST_F(StackWindows, TakenFromAnotherStack)
{
	StackWithNotedWindow *t_one = new StackWithNotedWindow;
	StackWithNotedWindow *t_two = new StackWithNotedWindow;
	EXPECT_TRUE(t_one -> createwindow());
	EXPECT_TRUE(t_two -> createwindow());
	Window t_window = t_one -> getwindowalways();
	t_one -> asked_for();
	t_two -> asked_for();

	t_two -> getstackwindow() . Take(t_one -> getstackwindow());
	EXPECT_EQ("take", t_two -> asked_for());
	EXPECT_EQ(t_window, t_two -> getwindowalways());
	EXPECT_FALSE(t_one -> haswindow());
	EXPECT_EQ("", t_one -> asked_for());

	delete t_one;
	EXPECT_TRUE(t_two -> haswindow());
	delete t_two;
}

// Menus are not for the window manager. A stack without a window has nothing to open
TEST_F(StackWindows, Opened)
{
	StackWithNotedWindow *t_stack = new StackWithNotedWindow;
	t_stack -> openwindow(False);
	EXPECT_EQ("", t_stack -> asked_for());

	EXPECT_TRUE(t_stack -> createwindow());
	t_stack -> asked_for();
	t_stack -> openwindow(False);
	t_stack -> openwindow(True);
	EXPECT_EQ("open open-menu", t_stack -> asked_for());

	t_stack -> enablewindow(false);
	t_stack -> enablewindow(true);
	EXPECT_EQ("disable enable", t_stack -> asked_for());
	delete t_stack;
}

// What a stack has its window do. The system hears nothing of it while there is none, as in an
// engine that was started without a user interface
TEST_F(StackWindows, AskedOnlyWhileThereIsOne)
{
	StackWithNotedWindow *t_stack = new StackWithNotedWindow;
	OXTStackWindow& t_window = t_stack -> getstackwindow();
	auto ask_for_all = [&t_window]
	{
		t_window . Open(false);
		t_window . SetTitle(OXTSTR("One"));
		t_window . TakeKeyboard();
		t_window . SetCursor(nil);
		t_window . Iconify();
		t_window . Uniconify();
		t_window . Raise();
		t_window . Close();
	};

	ask_for_all();
	EXPECT_EQ("", t_stack -> asked_for());

	EXPECT_TRUE(t_stack -> createwindow());
	t_stack -> asked_for();
	ask_for_all();
	EXPECT_EQ("open title(One) keyboard no-cursor iconify uniconify raise close", t_stack -> asked_for());
	t_stack -> raise();
	EXPECT_EQ("raise", t_stack -> asked_for());

	t_window . Destroy();
	EXPECT_EQ("destroy", t_stack -> asked_for());
	ask_for_all();
	EXPECT_EQ("", t_stack -> asked_for());
	delete t_stack;
}

// The window gets the stack's rect, and how large it may be, where there is a window
TEST_F(StackWindows, Sized)
{
	StackWithNotedWindow *t_stack = new StackWithNotedWindow;
	t_stack -> view_setrect(OXTU_make_rect(10, 20, 300, 200));
	EXPECT_EQ("", t_stack -> asked_for());

	EXPECT_TRUE(t_stack -> createwindow());
	t_stack -> asked_for();
	t_stack -> view_setrect(OXTU_make_rect(10, 20, 300, 200));
	EXPECT_EQ("", t_stack -> asked_for());
	t_stack -> view_setrect(OXTU_make_rect(11, 21, 301, 201));
	EXPECT_EQ("limits rect(11,21,301,201)", t_stack -> asked_for());
	delete t_stack;
}

// The one before is given back, and the last one when the window goes
TEST_F(StackWindows, Shaped)
{
	StackWithNotedWindow *t_stack = new StackWithNotedWindow;
	EXPECT_TRUE(t_stack -> createwindow());
	t_stack -> asked_for();
	EXPECT_EQ(nullptr, t_stack -> getwindowshape());

	OXTStackWindow& t_window = t_stack -> getstackwindow();
	OXTWindowShape *t_shape = make_shape(1);
	t_window . SetShape(t_shape);
	EXPECT_EQ("shape", t_stack -> asked_for());
	EXPECT_EQ(t_shape, t_stack -> getwindowshape());

	t_window . SetShape(make_shape(2));
	EXPECT_EQ("no-shape(1) shape", t_stack -> asked_for());

	t_stack -> stop_externals();
	EXPECT_EQ("detach no-shape(2)", t_stack -> asked_for());
	EXPECT_EQ(nullptr, t_stack -> getwindowshape());
	t_window . DestroyShape();
	EXPECT_EQ("", t_stack -> asked_for());

	t_window . SetShape(make_shape(3));
	t_stack -> asked_for();
	std::shared_ptr<std::string> t_log = t_stack -> m_log;
	delete t_stack;
	EXPECT_EQ("no-shape(3) destroy ", *t_log);
}

#if defined(_DESKTOP)
// However often it was set before the window is updated, the window is given the last one, once
TEST_F(StackWindows, SeenThrough)
{
	StackWithNotedWindow *t_stack = new StackWithNotedWindow;
	OXTExecContext ctxt(nil, nil, nil);
	EXPECT_TRUE(t_stack -> createwindow());
	t_stack -> asked_for();

	t_stack -> SetBlendLevel(ctxt, 99);
	t_stack -> SetBlendLevel(ctxt, 50);
	EXPECT_EQ("", t_stack -> asked_for());
	t_stack -> applyupdates();
	EXPECT_EQ("opacity(127)", t_stack -> asked_for());
	t_stack -> applyupdates();
	EXPECT_EQ("", t_stack -> asked_for());

	t_stack -> SetBlendLevel(ctxt, 20);
	t_stack -> SetBlendLevel(ctxt, 50);
	t_stack -> applyupdates();
	EXPECT_EQ("", t_stack -> asked_for());
	delete t_stack;
}

// A stack that takes the window of another one is seen as it says itself, not as the other was
TEST_F(StackWindows, SeenThroughAfterItIsTaken)
{
	StackWithNotedWindow *t_one = new StackWithNotedWindow;
	StackWithNotedWindow *t_two = new StackWithNotedWindow;
	OXTExecContext ctxt(nil, nil, nil);
	EXPECT_TRUE(t_one -> createwindow());
	t_one -> SetBlendLevel(ctxt, 50);
	t_one -> applyupdates();

	t_two -> getstackwindow() . Take(t_one -> getstackwindow());
	t_two -> asked_for();
	t_two -> applyupdates();
	EXPECT_EQ("opacity(255)", t_two -> asked_for());
	t_two -> applyupdates();
	EXPECT_EQ("", t_two -> asked_for());

	delete t_one;
	delete t_two;
}
#endif
