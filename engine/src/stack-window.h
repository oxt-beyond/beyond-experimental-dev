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

#ifndef __OXT_STACK_WINDOW__
#define __OXT_STACK_WINDOW__

#include "stack.h"

// The window of a stack.
//
// A stack has one of these from its first moment to its last. It knows what the stack is, its
// mode, its size, its decorations, and asks this for everything that the system has to do for
// it. Whether there is a window on the screen is another question: none is made before the
// stack opens, and a stack that is closed can keep the one it had, hidden.
//
// This class is for a system that has no windows, which is the server: it answers every
// question and does nothing. Each system with windows has a class made from it:
//
//   Windows          OXTWindowsStackWindow   w32-window.h
//   macOS            OXTMacStackWindow       desktop-stack.cpp
//   Linux            OXTLinuxStackWindow     lnx-window.h
//   the web page     OXTWebStackWindow       em-stack.cpp
//   phones           OXTMobileStackWindow    mblstack.h
//
// What is the same on the first three is in OXTDesktopStackWindow (dskstack.h). Sizes and
// places are in logical coordinates, as the stack has them.
class OXTStackWindow
{
public:
	// The one that a stack has on this system. Each system has this function
	static OXTStackWindow *Create(OXTStack& p_stack);

	explicit OXTStackWindow(OXTStack& p_stack);
	virtual ~OXTStackWindow(void);

	OXTStackWindow(const OXTStackWindow&) = delete;
	OXTStackWindow& operator=(const OXTStackWindow&) = delete;

	// What the system knows the window by. It is nil as long as there is none
	Window GetHandle(void) const { return m_handle; }
	bool Exists(void) const { return m_handle != nil; }

	//////////

	// There is none: make one, for what the stack is now. It is not on the screen yet
	virtual void Make(void);

	// Take the one that another stack had. That has none then
	virtual void Take(OXTStackWindow& x_other);

	void Destroy(void);

	// The stack begins to use the window, which was just made or taken. It has done so, and
	// gives it up or has it destroyed next
	virtual void Attach(void);
	virtual void Detach(void);

	//////////

	// Put it on the screen, or take it off. The window manager has no part in a menu or a
	// tooltip (p_override). Nothing happens, here and down to TakeKeyboard, when there is no
	// window
	void Open(bool p_override);
	void Close(void);

	// In front of the other windows, and made small (an icon, or in the taskbar or the Dock)
	// and large again
	void Raise(void);
	void Iconify(void);
	void Uniconify(void);

	// What its title bar says, and the cursor that the mouse has over it
	void SetTitle(OXTStringRef p_title);
	void SetCursor(OXTCursorRef p_cursor);

	// The keys that a person presses are for this window now
	void TakeKeyboard(void);

	//////////

	// The stack's mode, decorations or other looks are different now
	virtual void UpdateStyle(void);
	virtual void UpdateSizeLimits(void);
	virtual void UpdateModifiedMark(void);
	virtual void UpdateIgnoresMouse(void);
	virtual void UpdateDocumentFilename(void);

	// A dialog takes the mouse and the keys from the windows of other stacks
	virtual void SetEnabled(bool p_enabled);

	//////////

	// Where the contents are to be
	virtual void SetRect(const OXTRectangle& p_rect);

	// Where they are now
	virtual OXTRectangle GetRect(void) const;

	// Where the window is, with its frame. That is where it will be, while the system or the
	// stack still has that to do. x_transform is the one from the stack to the view, and is
	// changed when that will be another one
	virtual OXTRectangle GetRectWithFrame(OXTGAffineTransform& x_transform) const;

	// Draw this part of it now. The second one has p_callback draw it, for a visual effect
	virtual void Draw(OXTRegionRef p_region);
	virtual void DrawWith(OXTRegionRef p_region, OXTStackUpdateCallback p_callback, void *p_context);

	// A visual effect of this part of the stack is about to begin
	virtual void PrepareForEffect(const OXTRectangle& p_rect);

	// Nothing of what it showed can be kept when it gets another size
	virtual bool IsEmptyWhenResized(void) const;

	//////////

	// From 0, which nobody sees, to 255
	virtual void SetOpacity(uint8_t p_opacity);

	// The blendLevel that the window was given the opacity of. The stack can have another one
	// by now, and the window gets that with the next update
	uint1 GetBlendLevel(void) const { return m_blend_level; }
	void SetBlendLevel(uint1 p_blend_level) { m_blend_level = p_blend_level; }

	//////////

	// The windowShape. It is the window's once it is set, and gone with the next one
	OXTWindowShape *GetShape(void) const { return m_shape; }
	void SetShape(OXTWindowShape *p_shape);
	void DestroyShape(void);

protected:
	// What the system has to do for the functions above. There is a window when these are called
	virtual void DoOpen(bool p_override);
	virtual void DoClose(void);
	virtual void DoRaise(void);
	virtual void DoIconify(void);
	virtual void DoUniconify(void);
	virtual void DoSetTitle(OXTStringRef p_title);
	virtual void DoSetCursor(OXTCursorRef p_cursor);
	virtual void DoTakeKeyboard(void);
	virtual void DoDestroy(void);

	// The window gets the shape that was just set
	virtual void ShapeChanged(void);
	// What the system has made of a shape is not needed any more
	virtual void FreeShapeHandle(OXTWindowShape& x_shape);

	// The shape is cut into the edge of the window. (A shape that is not sharp, or a card that
	// isn't opaque, is drawn with an alpha channel)
	bool HasSharpShape(void) const { return m_shape != nil && m_shape->is_sharp; }

	OXTStack& m_stack;
	Window m_handle = nil;

private:
	OXTWindowShape *m_shape = nil;
	uint1 m_blend_level = 100;
};

#endif
