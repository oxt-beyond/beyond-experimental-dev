/*                                                                     -*-c++-*-

Copyright (C) 2003-2015 LiveCode Ltd.

This file is part of LiveCode.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

LiveCode is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with LiveCode.  If not see <http://www.gnu.org/licenses/>.  */

/* Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
   (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

#include "prefix.h"

#include "em-dc.h"
#include "em-view.h"
#include "em-surface.h"
#include "em-util.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "sysdefs.h"
#include "stack.h"
#include "stack-window.h"
#include "stacklst.h"
#include "cursors.h"
#include "dragdrop.h"
#include "resolution.h"
#include "graphics_util.h"
#include "globals.h"
#include "startup.h"
#include "interface-settings.h"
#include "redraw.h"

#include "region.h"

/* ================================================================
 * What a stack takes of the page
 * ================================================================ */

/* OXT-Beyond: whether a stack takes the user's mouse and keys. A modal
 * dialog disables the stacks under it (OXTOpenStacksEnableForModal(),
 * which a window calls as it opens and closes, as the Linux engine's do),
 * and a disabled stack gets none of the page's mouse or key events, as a
 * disabled window gets none on the desktop. em-event.js asks before it
 * gives a stack the keyboard. */
bool OXTEmscriptenStackTakesEvents(OXTStack *p_stack)
{
	return p_stack == nil || !p_stack->getextendedstate(ECS_DISABLED_FOR_MODAL);
}

/* OXT-Beyond: whether the system would make a stack's window the active
 * one, which has the keyboard, when it opens: a toplevel stack's, a
 * dialog's or a sheet's, not a palette's, a menu's or a tooltip's */
bool OXTEmscriptenStackTakesKeyboard(OXTStack *p_stack)
{
	switch (p_stack->getmode())
	{
	case WM_TOP_LEVEL:
	case WM_TOP_LEVEL_LOCKED:
	case WM_MODELESS:
	case WM_MODAL:
	case WM_SHEET:
		return true;
	default:
		return false;
	}
}

/* ================================================================
 * The window of a stack: one in the page, or its canvas
 * ================================================================ */

class OXTWebStackWindow: public OXTStackWindow
{
public:
	using OXTStackWindow::OXTStackWindow;

	void Make() override;

	void UpdateStyle() override;
	void UpdateSizeLimits() override;
	void UpdateIgnoresMouse() override;
	void SetEnabled(bool p_enable) override;

	void SetRect(const OXTRectangle& p_rect) override;
	OXTRectangle GetRect() const override;
	OXTRectangle GetRectWithFrame(OXTGAffineTransform& x_transform) const override;
	void Draw(OXTRegionRef p_region) override;
	bool IsEmptyWhenResized() const override;
	void SetOpacity(uint8_t p_level) override;

protected:
	void DoOpen(bool p_override) override;
	void DoClose() override;
	void DoRaise() override;
	void DoSetTitle(OXTStringRef p_title) override;
	void DoSetCursor(OXTCursorRef p_cursor) override;
	void DoDestroy() override;

private:
	/* (in the pixels of the canvas) */
	void DrawOnCanvas(OXTRegionRef p_region);
};

OXTStackWindow *
OXTStackWindow::Create(OXTStack& p_stack)
{
	return new (nothrow) OXTWebStackWindow(p_stack);
}

void
OXTWebStackWindow::Make()
{
	m_stack.view_setbackingscale(OXTResGetPixelScale());

	/* OXT-Beyond: an engine without a user interface (a web worker's,
	 * em-dc-mainloop.cpp) makes no window for a stack, as the desktop's
	 * makes none (desktop-stack.cpp): a worker has no page to put one
	 * in, and the stack opens without one */
	if (!OXTStartupHasUI())
	{
		return;
	}

	uint32_t t_window = OXTEmscriptenCreateWindow();
	m_handle = reinterpret_cast<Window>(t_window);

	/* OXT-Beyond: the window's opacity, and whether it lets the mouse
	 * through, as the desktop's (desktop-stack.cpp) */
	SetOpacity(m_stack.getopacity());
	/* and the opacity it has (OXTStack::SetBlendLevel) */
	SetBlendLevel(m_stack.getblendlevel());
	UpdateIgnoresMouse();

	/* By default, don't draw anything */
	m_stack.setextendedstate(true, ECS_DONTDRAW);
}

/* ================================================================
 * Window management
 * ================================================================ */

void
OXTWebStackWindow::DoOpen(bool p_override)
{
	/* Make sure to reset the geometry on the window before mapping it. */
	m_stack.setgeom();

	uint32_t t_window = reinterpret_cast<uint32_t>(m_handle);
	/* OXT-Beyond: the engine opens a window that is already on the screen
	 * too (setting a shown stack's visible, its decorations, ...) */
	bool t_was_visible = OXTEmscriptenGetWindowVisible(t_window);
	OXTEmscriptenSetWindowVisible(t_window, true);

	/* Enable drawing */
	m_stack.view_activatetilecache();

	m_stack.setextendedstate(false, ECS_DONTDRAW);

	/* Set up view to match window, as far as possible. The window's rect
	 * is in points (CSS pixels); its canvas has as many pixels as the
	 * device has there (Draw()). */
	OXTEmscriptenSetWindowRect(t_window, m_stack.view_getrect());

	m_stack.view_configure(true);
	m_stack.dirtyall();

	/* OXT-Beyond: a modal dialog disables the stacks under it, as on the
	 * desktop (lnx-window.cpp), and the window that the system would make
	 * the active one takes the keyboard when the stacks have it. Only when
	 * it comes onto the screen: showing a window that is there already does
	 * not activate it on the desktop, so the palette or window the user
	 * clicked keeps the keyboard (the IDE's Script Editor reopens its
	 * window while the user types in the Message Box). */
	OXTOpenStacksEnableForModal(m_handle, false);
	if (!t_was_visible && OXTEmscriptenStackTakesKeyboard(&m_stack))
		OXTEmscriptenPassKeyboard(0, t_window);
}

void
OXTWebStackWindow::DoClose()
{
	/* OXT-Beyond: the stacks that a modal dialog disabled are enabled
	 * again (the closing stack has left the list), and when the closing
	 * window has the keyboard, the window that the system would make the
	 * active one now takes it */
	OXTOpenStacksEnableForModal(m_handle, true);
	uint32_t t_next = 0;
	for (uindex_t i = 0; i < OXTOpenStacksGetCount() && t_next == 0; i++)
	{
		OXTStack *t_stack = OXTOpenStacksGet(i);
		if (t_stack->getw() != nil && t_stack->getw() != m_handle &&
		    t_stack->isvisible() && OXTEmscriptenStackTakesKeyboard(t_stack) &&
		    OXTEmscriptenStackTakesEvents(t_stack))
			t_next = reinterpret_cast<uint32_t>(t_stack->getw());
	}

	uint32_t t_window = reinterpret_cast<uint32_t>(m_handle);
	OXTEmscriptenPassKeyboard(t_window, t_next);
	OXTEmscriptenSetWindowVisible(t_window, false);
}

void
OXTWebStackWindow::DoRaise()
{
	OXTEmscriptenRaiseWindow(reinterpret_cast<uint32_t>(m_handle));
}

/* OXT-Beyond: a stack's title (or name) is in its window's title bar, as
 * on the desktop. The main stack's window is the page's canvas, which has
 * none: the page's own title is the stack's when it is built. */
void
OXTWebStackWindow::DoSetTitle(OXTStringRef p_title)
{
	OXTAutoStringRefAsUTF16String t_title;
	if (!t_title.Lock(p_title))
		return;

	OXTEmscriptenSetWindowTitle(reinterpret_cast<uint32_t>(m_handle), t_title.Ptr(), t_title.Size());
}

void
OXTWebStackWindow::DoSetCursor(OXTCursorRef p_cursor)
{
	// Disable cursor setting when we are a drag-target
	if (OXTDragDropIsTarget())
		return;

	if (p_cursor == nil)
		p_cursor = OXTCursorsGetStandard(PI_ARROW);

	OXTEmscriptenSetWindowCursor(reinterpret_cast<uint32_t>(m_handle), p_cursor != nil ? p_cursor->id : 0);
}

void
OXTWebStackWindow::DoDestroy()
{
	OXTEmscriptenDestroyWindow(reinterpret_cast<uint32_t>(m_handle));
}

/* In points (CSS pixels), whatever the device's pixel scale */
OXTRectangle
OXTWebStackWindow::GetRect() const
{
	/* (A web worker's stacks have no windows. This is what they have for
	 * their view) */
	if (m_handle == nil)
		return OXTRectangleMake(0, 0, 32, 32);

	return OXTEmscriptenGetWindowRect(reinterpret_cast<uint32_t>(m_handle));
}

void
OXTStack::setgeom()
{
	if (!opened)
		return;

	OXTRectangle t_old_rect;
	t_old_rect = rect;

	rect = view_setstackviewport(rect);

	/* Resize the stack, if necessary */
	state &= ~CS_NEED_RESIZE;

	if (t_old_rect.x      != rect.x ||
	    t_old_rect.y      != rect.y ||
	    t_old_rect.width  != rect.width ||
	    t_old_rect.height != rect.height)
	{
		resize(t_old_rect.width, t_old_rect.height);
	}
}

/* ================================================================
 * View management
 * ================================================================ */

/* (The page gives a canvas that gets another size an empty one) */
bool OXTWebStackWindow::IsEmptyWhenResized() const
{
	return true;
}

void OXTWebStackWindow::Draw(OXTRegionRef p_dirty_region)
{
	OXTRegionRef t_scaled_region;
	t_scaled_region = nil;
	
	OXTRegionRef t_screen_region;
	t_screen_region = nil;
	
	OXTGFloat t_scale;
	t_scale = OXTResGetPixelScale();
	
	if (t_scale != 1.0)
	{
		/* UNCHECKED */ OXTRegionTransform(p_dirty_region, OXTGAffineTransformMakeScale(t_scale, t_scale), t_scaled_region);
		t_screen_region = t_scaled_region;
	}
	else
		t_screen_region = p_dirty_region;
	
	DrawOnCanvas(t_screen_region);
	
	if (t_scaled_region != nil)
		OXTRegionDestroy(t_scaled_region);
}

void OXTWebStackWindow::DrawOnCanvas(OXTRegionRef p_region)
{
	/* dirtyrect() calls that occur prior to configure() being called
	 * for the first time will result in an update region being too
	 * big. Restrict to a valid region. */

	uint32_t t_window = reinterpret_cast<uint32_t>(m_handle);
	
	OXTRectangle t_window_rect = OXTEmscriptenGetWindowRect(t_window);
	OXTRectangle t_canvas_rect = OXTRectangleGetScaledCeilingRect(t_window_rect, OXTResGetPixelScale());
	t_canvas_rect.x = t_canvas_rect.y = 0;

	OXTGRegionRef t_region = OXTGRegionRef(p_region);

	OXTGRegionIntersectRect(t_region, OXTRectangleToOXTGIntegerRectangle(t_canvas_rect));

	OXTEmscriptenSyncCanvasSize(t_window, t_canvas_rect.width, t_canvas_rect.height);

	// IM-2014-01-30: [[ HiDPI ]] Ensure stack backing scale is set
	m_stack.view_setbackingscale(OXTResGetPixelScale());

	OXTHtmlCanvasStackSurface t_surface(t_window, OXTGRegionGetBounds(t_region));
	if (t_surface.Lock())
	{
		m_stack.view_surface_paint(&t_surface, t_region);
		t_surface.Unlock();
	}
}

void
OXTWebStackWindow::SetRect(const OXTRectangle &p_rect)
{
	uint32_t t_window = reinterpret_cast<uint32_t>(m_handle);

	OXTEmscriptenSetWindowRect(t_window, p_rect);
}

OXTRectangle OXTWebStackWindow::GetRectWithFrame(OXTGAffineTransform&) const
{
	/* OXT-Beyond: the window's rect with its frame (its title bar and
	 * border, em-dc.js), as on the desktop. While the screen is locked, a
	 * stack that is moved or resized keeps its window where it was until
	 * the screen is unlocked, so the window's rect is where it will be: the
	 * stack's with the frame around it, as the Linux engine does
	 * (lnx-window.cpp). Before, the effective rect of the stack was where its
	 * window had been until the screen was unlocked. */
	uint32_t t_window = reinterpret_cast<uint32_t>(m_handle);

	OXTRectangle t_frame_rect = OXTEmscriptenGetWindowFrameRect(t_window);
	if (OXTRedrawIsScreenLocked())
	{
		OXTRectangle t_content_rect = OXTEmscriptenGetWindowRect(t_window);
		OXTRectangle t_rect = OXTRectangleGetTransformedBounds(m_stack.getrect(), m_stack.view_getviewtransform());
		t_rect.x -= t_content_rect.x - t_frame_rect.x;
		t_rect.y -= t_content_rect.y - t_frame_rect.y;
		t_rect.width += t_frame_rect.width - t_content_rect.width;
		t_rect.height += t_frame_rect.height - t_content_rect.height;
		return t_rect;
	}

	return t_frame_rect;
}

/* ================================================================
 * Window frames
 * ================================================================ */

/* OXT-Beyond: the frame of the stack's window, as a desktop gives a
 * window its decorations (lnx-window.cpp): a title bar with a close box for
 * a toplevel, modeless or modal stack, a narrower one for a palette, and
 * edges that resize the window of a resizable stack; none for menus,
 * popups, tooltips and drawers, nor when the decorations leave out the
 * title or give the window a shape, nor for a fullscreen stack. The page
 * keeps palettes (unless the raisePalettes is false) and system windows
 * above the other stacks, dialogs above those, and menus above all
 * (em-dc.js). The main stack's window, which is the page's canvas, has no
 * frame. */
void
OXTWebStackWindow::UpdateStyle()
{
	if (!m_stack.getopened() || !OXTStartupHasUI() || m_handle == nil)
		return;

	int32_t t_frame = kOXTEmscriptenWindowFrameNone;
	int32_t t_layer = kOXTEmscriptenWindowLayerNormal;
	bool t_close = true;
	switch (m_stack.getrealmode())
	{
	case WM_TOP_LEVEL:
	case WM_TOP_LEVEL_LOCKED:
	case WM_MODELESS:
		t_frame = kOXTEmscriptenWindowFrameTitle;
		break;
	case WM_PALETTE:
		t_frame = kOXTEmscriptenWindowFrameUtility;
		if (OXTInterfaceWindowSettings() . raise_palettes)
			t_layer = kOXTEmscriptenWindowLayerPalette;
		break;
	case WM_MODAL:
	case WM_SHEET:
		t_frame = kOXTEmscriptenWindowFrameTitle;
		t_layer = kOXTEmscriptenWindowLayerModal;
		break;
	case WM_DRAWER:
		break;
	case WM_LICENSE:
		t_layer = kOXTEmscriptenWindowLayerModal;
		break;
	default:
		t_layer = kOXTEmscriptenWindowLayerPopup;
		break;
	}

	if (t_frame != kOXTEmscriptenWindowFrameNone && m_stack.getflag(F_DECORATIONS))
	{
		if ((m_stack.getdecorations() & WD_TITLE) == 0 || (m_stack.getdecorations() & WD_SHAPE) != 0)
			t_frame = kOXTEmscriptenWindowFrameNone;
		t_close = (m_stack.getdecorations() & WD_CLOSE) != 0;
	}

	/* A fullscreen stack's window covers the screen, with no frame */
	if (m_stack.view_getfullscreen())
		t_frame = kOXTEmscriptenWindowFrameNone;

	/* A system window floats above the other stacks */
	if (m_stack.getflag(F_DECORATIONS) && (m_stack.getdecorations() & WD_UTILITY) &&
	    t_layer < kOXTEmscriptenWindowLayerPalette)
		t_layer = kOXTEmscriptenWindowLayerPalette;

	OXTEmscriptenSetWindowFrame(reinterpret_cast<uint32_t>(m_handle), t_frame,
	                           t_frame != kOXTEmscriptenWindowFrameNone && t_close,
	                           m_stack.getflag(F_RESIZABLE), t_layer);
	UpdateSizeLimits();
}

/* OXT-Beyond: the sizes that the user can resize the stack's window to
 * by the edges of its frame, as the Linux engine gives the window manager
 * (lnx-window.cpp) */
void
OXTWebStackWindow::UpdateSizeLimits()
{
	if (!m_stack.getopened() || !OXTStartupHasUI() || m_handle == nil)
		return;

	if (m_stack.getflag(F_RESIZABLE))
		OXTEmscriptenSetWindowSizeLimits(reinterpret_cast<uint32_t>(m_handle),
		                                m_stack.getminwidth(), m_stack.getminheight(), m_stack.getmaxwidth(), m_stack.getmaxheight());
	else
	{
		OXTRectangle t_rect = m_stack.view_getrect();
		OXTEmscriptenSetWindowSizeLimits(reinterpret_cast<uint32_t>(m_handle),
		                                t_rect.width, t_rect.height, t_rect.width, t_rect.height);
	}
}

/* ================================================================
 * What the page does with it
 * ================================================================ */

/* OXT-Beyond: a stack whose ignoreMouseEvents is true lets the mouse
 * through its window to what is under it in the page, as on the desktop
 * (em-dc.js) */
void
OXTWebStackWindow::UpdateIgnoresMouse()
{
	if (m_handle != nil)
		OXTEmscriptenSetWindowIgnoresMouse(reinterpret_cast<uint32_t>(m_handle),
		                                  m_stack.getextendedstate(ECS_IGNORE_MOUSE_EVENTS));
}

/* OXT-Beyond: the stack's blendLevel makes its window see-through, as on
 * the desktop (em-dc.js) */
void
OXTWebStackWindow::SetOpacity(uint8_t p_level)
{
	if (m_handle != nil)
		OXTEmscriptenSetWindowOpacity(reinterpret_cast<uint32_t>(m_handle), p_level);
}

/* OXT-Beyond: a modal dialog disables the stacks under it
 * (OXTOpenStacksEnableForModal()), and a disabled stack then gets none of
 * the page's mouse or key events (OXTEmscriptenStackIsEnabled(), em-dc.cpp),
 * as a disabled window gets none on the desktop. Its canvas stays as it
 * is, and the user cannot move, resize or close its window (em-dc.js). */
void
OXTWebStackWindow::SetEnabled(bool p_enable)
{
	if (m_handle != nil)
		OXTEmscriptenSetWindowEnabled(reinterpret_cast<uint32_t>(m_handle), p_enable);
}
