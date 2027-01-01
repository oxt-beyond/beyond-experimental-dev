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

#ifndef __OXT_LINUX_WINDOW__
#define __OXT_LINUX_WINDOW__

// The window of a stack on Linux (lnx-window.cpp): what the window manager is told of it and
// asked for it. The window manager is a program of its own. It does what it is asked for a
// window when it comes to it, or does not do it at all.

#include "dskstack.h"

////////////////////////////////////////////////////////////////////////////////

// What was asked for a window, and with that what it can still become. Until the window
// manager has done it, the window's place and size are the old ones. Taking those for what
// the window will have went wrong:
//
// - A stack made wider and narrower again in one go stayed wide. For the second change the
//   window seemed to have the size already, and the window manager, which had not even begun
//   with the first, was not asked for it.
//
// - A stack hidden and shown, or closed and opened, in one go moved up by the height of its
//   title bar. The window manager takes a window that is hidden out of its frame, and mutter,
//   metacity and marco leave it where the frame was. The engine did not know that yet and did
//   not ask for the stack's place.
//
// - A stack made, given its size and gone to in one go could lose that size. mutter puts a
//   window into its frame some time after it was shown, and gives it the size again that it
//   had when the frame was begun. When the computer has much to do that can be seconds later,
//   and after the window has had the right size already.
//
// - A stack moved or sized in steps went back to an earlier step when the window manager had
//   come to that one only. A script that made a stack wider by one, a hundred times with a
//   millisecond between them, ended at any width.
//
// - A stack that opened was at the top left of the screen for a moment, in what its script
//   saw and was sent (moveStack), as its window can be until its frame has its place. With
//   openbox a stack that was restored was at the bottom of the screen for the time that
//   openbox shows its window coming up from there.
//
// All rects and sizes are in the screen's pixels, and times are those of
// OXTUIDC::clocktime().
class OXTLinuxWindowRequests
{
public:
	// The window has been made with this rect
	void made(const OXTRectangle& p_rect) { m_asked = m_rect = p_rect; }

	// It is to have p_wanted, and has p_has now. r_move and r_resize say what the window
	// manager is to be asked for. It is not asked for a place unless p_place is set.
	void ask(const OXTRectangle& p_wanted, const OXTRectangle& p_has, bool p_place, real8 p_now, bool& r_move, bool& r_resize);

	// The window comes up on the screen. When it has been there before, it is asked for its
	// rect first, whatever rect it has: returns_to_screen() says so, once
	bool returns_to_screen();
	void opens(real8 p_now);

	// The window manager says that the window has the rect p_said, and it has p_has at this
	// moment. True when the stack is to have that too. False when the stack keeps its own rect:
	//
	// - The window had this place or size before the last request, or had been asked for it.
	//   r_move and r_resize say whether the window manager is to be asked for the stack's rect
	//   again.
	// - It is said to be where the stack is, and is elsewhere for now.
	// - It has just come up on the screen, and is still at the top left of that, where it was
	//   never asked to be.
	bool configured(const OXTRectangle& p_said, const OXTRectangle& p_has, real8 p_now, bool& r_move, bool& r_resize);

	// When nothing else has come some time after that, the window stays as it is: the window
	// manager has not done what it was asked for. This is that time (0 if there is none), and
	// believe() makes that the stack gets what the window has then. (But not the top left of
	// the screen while the window has just come up: it is looked at again)
	//
	// False when it is too early, and there is a new time: the window has just come up, does
	// not have its size, and the window manager has not said a word about it since it was
	// asked. It is busy with something else.
	real8 get_believed_at() const { return m_believed_at; }
	bool believe(const OXTRectangle& p_has, real8 p_now);

	// The rect that the stack has. The window will have it, while that is waited for
	bool is_waiting() const { return m_is_waiting; }
	const OXTRectangle& get_rect() const { return m_rect; }

private:
	enum { kOldRects = 64 };

	void doubt(real8 p_now);
	void remember(const OXTRectangle& p_rect);
	void forget();
	// Is this place, or this size, an old one?
	bool is_old(const OXTRectangle& p_rect, bool p_size) const;

	OXTRectangle m_rect = {0, 0, 0, 0};
	bool m_is_waiting = false;

	// The rect that was asked for last, and until when the window may still be on its way
	// there. After that it has the place and the size it seems to have, also when a person
	// gave it those
	OXTRectangle m_asked = {0, 0, 0, 0};
	real8 m_asked_until = 0;
	bool m_is_placed = true;

	// The window has been on the screen before, and is asked for its rect the next time
	// whatever it has
	bool m_was_shown = false;
	bool m_ask_always = false;

	// Until when a window that was shown may still be put into its frame, and be at the top
	// left of the screen for that, how often it has been asked for its rect again since, and
	// whether the window manager has said anything about the window after the last request
	real8 m_opening_until = 0;
	real8 m_placing_until = 0;
	uindex_t m_asked_again = 0;
	bool m_is_answered = false;

	// What it had, and was asked for, before the last request. A script that doesn't wait can
	// ask for more than are kept, and then anything the window manager says can be one of them
	OXTRectangle m_old[kOldRects];
	uindex_t m_old_count = 0;
	bool m_is_old_full = false;
	real8 m_believed_at = 0;
	// The stack gets what the window has, though that is an old rect
	bool m_is_believed = false;
};

// The same for a window. Its window manager says that it has the rect p_said: true if the stack
// is to have another one now, r_rect
bool OXTLinuxWindowConfigured(GdkWindow *window, const OXTRectangle& p_said, OXTRectangle& r_rect);

////////////////////////////////////////////////////////////////////////////////

// What the window manager is told that a stack's window is, and what it is asked to put
// around it and to let a person do
struct OXTLinuxWindowStyle
{
	GdkWindowTypeHint type;
	// The window manager leaves it alone: a menu, for example
	bool is_unmanaged;
	// GDK_DECOR_... and GDK_FUNC_...
	int decorations;
	int functions;
};

OXTLinuxWindowStyle OXTLinuxGetWindowStyle(const OXTWindowTraits& p_traits);

////////////////////////////////////////////////////////////////////////////////

// The window that GDK has for a stack
class OXTLinuxStackWindow: public OXTDesktopStackWindow
{
public:
	using OXTDesktopStackWindow::OXTDesktopStackWindow;

	void Make(void) override;

	void UpdateStyle(void) override;
	void UpdateSizeLimits(void) override;
	void SetEnabled(bool p_enable) override;

	void SetRect(const OXTRectangle& p_rect) override;
	void Draw(OXTRegionRef p_region) override;
	void SetOpacity(uint8_t p_level) override;

	// What is in this region of it, in the pixels of its surface, has to be drawn: GDK says so,
	// or the stack does (Draw)
	void Paint(OXTRegionRef p_region);

protected:
	void DoOpen(bool p_override) override;
	void DoClose(void) override;
	void DoRaise(void) override;
	void DoIconify(void) override;
	void DoUniconify(void) override;
	void DoSetTitle(OXTStringRef p_title) override;
	void DoSetCursor(OXTCursorRef p_cursor) override;
	void DoTakeKeyboard(void) override;
	void DoDestroy(void) override;

	OXTRectangle GetContentRect(void) const override;
	void GetFrame(OXTRectangle& r_content, OXTRectangle& r_frame) const override;
	void FreeShapeHandle(OXTWindowShape& x_shape) override;

private:
	// A dialog stays in front of the window that it belongs to
	void SetOwner(void);

	// In the screen's pixels, and in those of the surface
	void SetRectOnScreen(const OXTRectangle& p_rect, uint32_t p_minwidth, uint32_t p_minheight, uint32_t p_maxwidth, uint32_t p_maxheight);
	void DrawOnScreen(OXTRegionRef p_region);
};

////////////////////////////////////////////////////////////////////////////////

#endif
