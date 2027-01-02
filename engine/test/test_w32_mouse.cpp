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

// (the engine of a server has no windows)
#if defined(_WINDOWS_DESKTOP) && !defined(MODE_SERVER)

#include "engine_with_objects.h"

#include "clipboard.h"
#include "inputstate.h"

#include "w32dc.h"

////////////////////////////////////////////////////////////////////////////////

// What Windows says of the mouse when it has moved, and when it has not (w32-mouse.cpp). It is said
// here: the mouse itself does nothing. What comes of it with stacks is in the script tests
// (tests/lcs/core/interface/mouse-at-rest.livecodescript).

namespace
{

// How many moves have come to one of the windows, which are not the engine's
int s_moves = 0;

LRESULT CALLBACK count_moves(HWND p_window, UINT p_message, WPARAM p_wparam, LPARAM p_lparam)
{
	if (p_message == WM_MOUSEMOVE)
		s_moves++;
	return DefWindowProcW(p_window, p_message, p_wparam, p_lparam);
}

class MouseOnWindows : public EngineWithObjects
{
protected:
	void SetUp() override
	{
		EngineWithObjects::SetUp();
		// (a button that goes down empties what a drag would take along)
		OXTClipboard::OpenSystemClipboards();
		delete OXTscreen;
		m_screen = new OXTScreenDC;
		OXTScreenReplace(m_screen);
		OXTInputInitialize();
		for (HWND& t_window : m_windows)
		{
			t_window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 100, 100, HWND_MESSAGE, NULL, GetModuleHandleW(NULL), NULL);
			ASSERT_NE(HWND(NULL), t_window);
			SetWindowLongPtrW(t_window, GWLP_WNDPROC, LONG_PTR(count_moves));
		}
	}

	void TearDown() override
	{
		for (HWND t_window : m_windows)
			DestroyWindow(t_window);
		OXTInputInitialize();
		OXTClipboard::CloseSystemClipboards();
		EngineWithObjects::TearDown();
	}

	// How a message comes: just now or after it has waited, and whether the objects may hear of it
	OXTWindowsEventState& comes(bool p_now, bool p_dispatch)
	{
		OXTWindowsEventState& t_event = m_screen->getevent();
		t_event.live = p_now;
		t_event.dispatch = p_dispatch;
		t_event.handled = False;
		return t_event;
	}

	// Windows says that the mouse has moved to there. Whether the objects hear of it
	bool move(HWND p_window, int p_x, int p_y, bool p_now = true, bool p_dispatch = true)
	{
		MSG t_message = {p_window, WM_MOUSEMOVE, 0, MAKELPARAM(p_x, p_y)};
		OXTWindowsEventState& t_event = comes(p_now, p_dispatch);
		m_screen->HandleMouseMove(t_message);
		return t_event.handled;
	}

	// Somebody presses the first button there, or lets it go
	void button(UINT p_message, HWND p_window, int p_x, int p_y)
	{
		MSG t_message = {p_window, p_message, 0, MAKELPARAM(p_x, p_y)};
		comes(true, true);
		m_screen->HandleButton(t_message);
	}

	// How many moves Windows says now
	int waiting(void)
	{
		s_moves = 0;
		for (int i = 0; i < 5; i++)
		{
			Boolean t_abort, t_reset;
			m_screen->handle(0, True, True, t_abort, t_reset);
		}
		return s_moves;
	}

	static void expect_mouse(int p_x, int p_y)
	{
		EXPECT_EQ(p_x, OXTInputGetMouseX());
		EXPECT_EQ(p_y, OXTInputGetMouseY());
	}

	OXTScreenDC *m_screen = nil;
	HWND m_windows[2] = {NULL, NULL};
};

}  // namespace

// Windows says where it is when a window opens under it. A script that presses a button somewhere else
// has the mouse until it is through
TEST_F(MouseOnWindows, RestsWhileAScriptPresses)
{
	POINT t_mouse;
	if (!GetCursorPos(&t_mouse))
		GTEST_SKIP() << "there is no mouse";

	OXTInputSetMouseLoc(100, 200);
	m_screen->setscriptpress(true);
	EXPECT_FALSE(move(m_windows[0], 30, 40));
	expect_mouse(100, 200);

	// (a handler that hears of the press clicks as well)
	m_screen->setscriptpress(true);
	EXPECT_FALSE(move(m_windows[0], 50, 60));
	m_screen->setscriptpress(false);
	EXPECT_FALSE(move(m_windows[0], 70, 80));
	expect_mouse(100, 200);
	EXPECT_EQ(0, waiting());

	// Windows says it once more then
	m_screen->setscriptpress(false);
	EXPECT_EQ(1, waiting());
	m_screen->setscriptpress(true);
	m_screen->setscriptpress(false);
	EXPECT_EQ(0, waiting());

	EXPECT_TRUE(move(m_windows[0], 30, 40));
	expect_mouse(30, 40);
}

// Somebody presses a button of the mouse without a move, in a dialog that has come under it, say. The
// script that has opened it with a click waits until it closes
TEST_F(MouseOnWindows, IsUsedWhileAScriptPresses)
{
	POINT t_mouse;
	if (!GetCursorPos(&t_mouse))
		GTEST_SKIP() << "there is no mouse";

	OXTInputSetMouseLoc(100, 200);
	m_screen->setscriptpress(true);
	EXPECT_FALSE(move(m_windows[0], 30, 40));

	// (this one went down before the script began)
	button(WM_LBUTTONUP, m_windows[0], 30, 40);
	expect_mouse(100, 200);

	button(WM_LBUTTONDOWN, m_windows[0], 30, 40);
	expect_mouse(30, 40);
	button(WM_LBUTTONUP, m_windows[0], 30, 40);
	EXPECT_TRUE(move(m_windows[0], 31, 40));
	expect_mouse(31, 40);

	m_screen->setscriptpress(false);
	EXPECT_EQ(0, waiting());
}

// Windows says the same again and again. The same place in another window is another one, though
TEST_F(MouseOnWindows, MovesToTheSamePlaceInAnotherWindow)
{
	EXPECT_TRUE(move(m_windows[0], 30, 40));
	EXPECT_FALSE(move(m_windows[0], 30, 40));
	EXPECT_TRUE(move(m_windows[1], 30, 40));
	EXPECT_FALSE(move(m_windows[1], 30, 40));
	EXPECT_TRUE(move(m_windows[1], 31, 40));
	EXPECT_TRUE(move(m_windows[0], 31, 40));
}

// A move that comes while a script runs waits for its turn. The engine knows at once where the mouse is,
// and the objects hear of it then
TEST_F(MouseOnWindows, MovesOnceWhileAScriptRuns)
{
	EXPECT_TRUE(move(m_windows[0], 30, 40));
	EXPECT_FALSE(move(m_windows[0], 50, 60, true, false));
	expect_mouse(50, 60);
	EXPECT_FALSE(move(m_windows[0], 50, 60, true, false));
	EXPECT_TRUE(move(m_windows[0], 50, 60, false, true));
	EXPECT_FALSE(move(m_windows[0], 50, 60));
}

// One that has waited while a button was down tells nobody: what was pressed gets mouseUp then, wherever
// the button comes up, as it always did
TEST_F(MouseOnWindows, MovesNothingThatIsPressedOnceAScriptHasRun)
{
	EXPECT_TRUE(move(m_windows[0], 30, 40));
	EXPECT_FALSE(move(m_windows[0], 50, 60, true, false));
	OXTInputAddButtons(1);
	EXPECT_FALSE(move(m_windows[0], 50, 60, false, true));
	OXTInputRemoveButtons(1);
	expect_mouse(50, 60);
}

#endif
