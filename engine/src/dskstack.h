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

#ifndef __OXT_DESKTOP_STACK__
#define __OXT_DESKTOP_STACK__

#include "stack-window.h"

// The window of a stack: what is the same about it on Windows, macOS and Linux
// (dskstack.cpp). How each of them makes it is in w32-window.cpp, desktop-stack.cpp and
// lnx-window.cpp.

////////////////////////////////////////////////////////////////////////////////

// What a stack says about its window, as far as it decides what the window looks like and
// what a person can do with it. Each platform has one function that makes its own styles of
// this, and of nothing else, so that a test can ask it for every stack there can be.
struct OXTWindowTraits
{
	// How the stack is open, or will be
	Window_mode mode;
	bool is_resizable;

	// The stack has decorations of its own (WD_...). Without them, the mode decides
	bool has_decorations;
	uint32_t decorations;

	bool has_shape;
	// It is drawn with its alpha channel: its shape has one, or its card isn't opaque
	bool is_composited;
	// Its blendLevel isn't 0
	bool is_translucent;
	bool ignores_mouse;

	// Of its contents, in logical coordinates
	uint32_t width;
};

#if defined(_WINDOWS_DESKTOP)
// The WS_... and the WS_EX_... of its window (w32-window.cpp)
void OXTWin32GetWindowStyle(const OXTWindowTraits& p_traits, uint32_t& r_style, uint32_t& r_ex_style);
#endif

#if defined(_MAC_DESKTOP)
// The level of its window, and what is in the title bar (desktop-stack.cpp)
struct OXTMacWindowStyle
{
	OXTPlatformWindowStyle style;
	bool has_title;
	bool has_close_box;
	bool has_collapse_box;
	bool has_zoom_box;
	bool has_size_box;
};

OXTMacWindowStyle OXTMacGetWindowStyle(const OXTWindowTraits& p_traits);
#endif

////////////////////////////////////////////////////////////////////////////////

// The rect with the frame of a window whose contents will have p_rect: the frame is as wide
// on each side as that of the window is now, which has p_content for its contents and
// p_frame with its frame.
OXTRectangle OXTWindowGetRectWithFrame(const OXTRectangle& p_rect, const OXTRectangle& p_content, const OXTRectangle& p_frame);

////////////////////////////////////////////////////////////////////////////////

// What is the same about the window of a stack on the three of them
class OXTDesktopStackWindow: public OXTStackWindow
{
public:
	using OXTStackWindow::OXTStackWindow;

	// What the stack says about its window now
	OXTWindowTraits GetTraits(void) const;

	OXTRectangle GetRect(void) const override;
	OXTRectangle GetRectWithFrame(OXTGAffineTransform& x_transform) const override;

protected:
	// What GetRect says of a window that there is
	virtual OXTRectangle GetContentRect(void) const = 0;
	// The rects of the window as the system has it now, without and with its frame
	virtual void GetFrame(OXTRectangle& r_content, OXTRectangle& r_frame) const = 0;
};

////////////////////////////////////////////////////////////////////////////////

#endif
