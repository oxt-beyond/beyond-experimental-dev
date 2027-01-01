/* Copyright (C) 2003-2015 LiveCode Ltd.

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
   Seth Morrow (2026), Tom Perry (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

// The window of a stack on Windows: its style, how it is made and opened, and where it is

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "dispatch.h"
#include "stack.h"
#include "player.h"
#include "stacklst.h"
#include "util.h"
#include "oxttheme.h"
#include "globals.h"
#include "currentstacks.h"
#include "startup.h"
#include "interface-settings.h"
#include "region.h"
#include "nomemory.h"
#include "redraw.h"

#include "w32-appearance.h"
#include "w32dc.h"
#include "w32-window.h"
#include "w32dnd.h"

#include "resolution.h"

#include "graphics_util.h"

////////////////////////////////////////////////////////////////////////////////

extern OXTGFloat OXTWin32GetLogicalToScreenScale(void);

extern void OXTWin32RegionDestroy(HRGN p_region);
extern bool OXTWin32RegionOffset(HRGN p_region, int32_t p_dx, int32_t p_dy);
extern bool OXTRegionSetAsWindowShape(HRGN region, OXTSysWindowHandle window);

////////////////////////////////////////////////////////////////////////////////

static inline OXTRectangle OXTRectangleFromWin32RECT(const RECT &p_rect)
{
	return OXTRectangleMake(p_rect.left, p_rect.top, p_rect.right - p_rect.left, p_rect.bottom - p_rect.top);
}

void OXTWin32GetWindowStyle(const OXTWindowTraits& p_traits, uint32_t& r_style, uint32_t& r_ex_style)
{
	r_style = 0;
	r_ex_style = 0;

	// MW-2007-09-17: [[ Bug 5392 ]] Having decorations set will cause the mode and
	//   resizable properties to be ignored.
	bool t_process_mode;
	t_process_mode = true;

	// MW-2007-07-05: [[ Bug 2145 ]] Modal dialogs don't work well with window-
	//   shapes.
	if (p_traits.has_decorations)
	{
		if (p_traits.decorations & WD_TITLE)
			r_style |= WS_CAPTION;
		if (p_traits.decorations & WD_MENU)
			r_style |= WS_SYSMENU;
		if (p_traits.decorations & WD_MINIMIZE)
		{
			r_style |= WS_MINIMIZEBOX;
			r_style |= WS_SYSMENU;
		}
		if (p_traits.decorations & WD_MAXIMIZE)
		{
			r_style |= WS_MAXIMIZEBOX;
			r_style |= WS_SYSMENU;
		}
		if (p_traits.decorations & WD_UTILITY)
			r_ex_style |= WS_EX_TOPMOST;
		if (p_traits.decorations & WD_FORCETASKBAR)
			r_ex_style |= WS_EX_APPWINDOW;
		if (r_style == 0)
		{
			r_style = WS_POPUP;
			r_ex_style |= WS_EX_TOOLWINDOW;
			t_process_mode = false;
		}
	}
	else
		r_style = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;

	if (t_process_mode)
	{
		switch (p_traits.mode)
		{
		case WM_DRAWER:
		case WM_PALETTE:
			if (!p_traits.has_decorations || (p_traits.decorations & WD_TITLE) != 0)
				r_ex_style |= WS_EX_TOOLWINDOW;
			if (p_traits.is_resizable)
				r_style |= WS_THICKFRAME;
			break;
		case WM_MODAL:
		case WM_SHEET:
			r_style = DS_CENTER | DS_MODALFRAME;
			r_ex_style = WS_EX_DLGMODALFRAME;
			if (p_traits.is_resizable)
				r_style |= WS_THICKFRAME;
			if (!p_traits.has_decorations || (p_traits.decorations & WD_TITLE) != 0)
			{
				r_style |= WS_CAPTION | WS_POPUP;
				r_ex_style |= WS_EX_TOOLWINDOW;
			}
			// may need to set owner here
			break;
		case WM_MODELESS:
			r_style |= WS_DLGFRAME | DS_CENTER | WS_POPUP;
			if (p_traits.is_resizable)
				r_style |= WS_THICKFRAME;
			else
				r_style &= ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
			r_ex_style = WS_EX_TOOLWINDOW;
			break;
		case WM_TOP_LEVEL:
		case WM_TOP_LEVEL_LOCKED:
			// MW-2007-07-05: [[ Bug 2145 ]] Modal dialogs don't work well with window-
			//   shapes.
			if (!p_traits.has_decorations)
				r_style |= WS_OVERLAPPEDWINDOW;

			// MW-2006-03-20: Bug 2178 - If we are resizable make sure we have a thick-frame
			if (!p_traits.is_resizable)
				r_style &= ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
			else
				r_style |= WS_THICKFRAME;
			break;
		default:
			r_style = WS_POPUP;
			r_ex_style = WS_EX_TOPMOST | WS_EX_TOOLWINDOW;
			break;
		}
	}

	if (p_traits.has_decorations && (p_traits.decorations & WD_UTILITY) != 0)
	{
		r_ex_style |= WS_EX_TOPMOST;
		if (p_traits.is_resizable)
			r_style |= WS_THICKFRAME;
	}

	if (p_traits.is_composited)
	{
		r_style &= ~(WS_BORDER | WS_CAPTION | WS_DLGFRAME | WS_MAXIMIZEBOX | WS_MINIMIZEBOX | WS_SIZEBOX | WS_SYSMENU | WS_THICKFRAME);
		r_ex_style &= ~(WS_EX_CLIENTEDGE | WS_EX_DLGMODALFRAME | WS_EX_STATICEDGE | WS_EX_WINDOWEDGE);
		r_style |= WS_POPUP;
		r_ex_style |= WS_EX_LAYERED;
	}
	else if (p_traits.is_translucent)
		r_ex_style |= WS_EX_LAYERED;

	if (p_traits.ignores_mouse)
		r_ex_style |= WS_EX_LAYERED | WS_EX_TRANSPARENT;
}

void OXTWindowsStackWindow::GetStyle(uint32_t &wstyle, uint32_t &exstyle) const
{
	OXTWin32GetWindowStyle(GetTraits(), wstyle, exstyle);
}

static RECT getwrect(OXTRectangle rect, DWORD wstyle, DWORD exstyle)
{
	RECT wrect;
	wrect.left = rect.x;
	wrect.top = rect.y;
	wrect.right = rect.x + rect.width;
	wrect.bottom = rect.y + rect.height;
	AdjustWindowRectEx(&wrect, wstyle, False, exstyle);
	return wrect;
}

struct OXTNativeLayerReattachVisitor : public OXTObjectVisitor
{
public:
	virtual bool OnObject(OXTObject *p_control)
	{
		OXTNativeLayer *t_layer;
		t_layer = p_control->getNativeLayer();
		if (t_layer != nil && t_layer->isAttached())
		{
			// reattach native layer view to new window
			t_layer->OnDetach();
			t_layer->OnAttach();
		}

		return true;
	}
};

// OXT-Beyond: drop a window region Windows gave a window while its extended
// style was different (see OXTWindowsStackWindow::SetOpacity). Only for a window without
// a windowShape, whose region is the stack's own. Nothing else about the
// window changes: a frame recalculation (SWP_FRAMECHANGED) here was seen to
// ADD such a region on Windows Server 2022 (the CI runners), so there is
// none.
static void OXTWin32DropWindowRegion(HWND p_window)
{
	HRGN t_region;
	t_region = CreateRectRgn(0, 0, 0, 0);
	if (t_region == NULL)
		return;
	if (GetWindowRgn(p_window, t_region) != ERROR)
		SetWindowRgn(p_window, NULL, TRUE);
	DeleteObject(t_region);
}

// MW-2006-03-20: Bug 3316 - There seems absolutely no way of preventing flicker
//   when transitioning from no alpha to alpha. Therefore, we need to create a new
//   window opened *behind* the current window; show it; redraw it; then delete
//   the existing window.
void OXTWindowsStackWindow::SetOpacity(uint8_t p_level)
{
	// Do nothing if not NT
	if (OXTOSVersionGetCurrent() < OXTOSVersionMake(5,0,0))
		return;

	if (!m_stack.isopaque() || (GetShape() != NULL && !HasSharpShape()))
		ShowBuffer();
	else if (m_handle != NULL)
	{
		HWND t_old_window;
		t_old_window = NULL;

		DWORD t_old_long, t_new_long;
		t_old_long = GetWindowLong((HWND)m_handle -> handle . window, GWL_EXSTYLE);

		// (A window that lets the mouse through is layered for that)
		if (p_level == 255 && !m_stack.getextendedstate(ECS_IGNORE_MOUSE_EVENTS))
			t_new_long = t_old_long & ~WS_EX_LAYERED;
		else
			t_new_long = t_old_long | WS_EX_LAYERED;

		if (t_new_long != t_old_long)
		{
			bool t_visible;
			t_visible = IsWindowVisible((HWND)m_handle -> handle . window) != FALSE;
			if (t_visible && (t_new_long & WS_EX_LAYERED) != 0)
				t_old_window = (HWND)m_handle -> handle . window;
			// OXT-Beyond: a visible window with a title bar that stops being
			// translucent (its blendLevel back to 0) gets a new window too,
			// as one that starts being translucent always has (above). Taking
			// WS_EX_LAYERED off the window in place leaves the window
			// manager with the title bar it laid out while the window was
			// layered: on Windows 11 a shorter title bar with smaller,
			// classic caption buttons, about one button to the right of the
			// ones DWM draws, so a click on the minimize button DWM draws
			// hit-tests as title bar and does nothing. The IDE's menubar
			// opens at blendLevel 99 and goes to 0 once the IDE has started,
			// and its minimize button did nothing (seen on Windows 11 25H2:
			// WM_GETTITLEBARINFOEX gave a 50 px title bar with 78x46
			// buttons where a window that was never layered had 62 px and
			// 107x64). Dropping the window region alone (0.2.7-rc.6.12) did
			// not fix it. A new window is laid out as any other, like the
			// window the stack would get if it were opened opaque. Without
			// a title bar or while hidden the window is changed in place,
			// as before, and so is a minimized or maximized one, which a new
			// window would show restored.
			else if (t_visible && (t_old_long & WS_EX_LAYERED) != 0 && GetShape() == nil &&
					 (GetWindowLong((HWND)m_handle -> handle . window, GWL_STYLE) & WS_CAPTION) == WS_CAPTION &&
					 !IsIconic((HWND)m_handle -> handle . window) && !IsZoomed((HWND)m_handle -> handle . window))
				t_old_window = (HWND)m_handle -> handle . window;
			else
			{
				SetWindowLong((HWND)m_handle -> handle . window, GWL_EXSTYLE, t_new_long);

				// OXT-Beyond: a stack that stops being translucent (its
				// blendLevel back to 0) keeps the frame Windows gave it while
				// it was layered: on Windows 11 the old themed frame region
				// (its top corners cut) and that frame's caption-button
				// layout, so a click on the minimize button DWM draws is
				// tested against the old layout and lands on the title bar.
				// The IDE's menubar opens at blendLevel 99 and is moved and
				// sized before it goes to 0, and its minimize button did
				// nothing. Without a windowShape a stack never has a region
				// of its own, so drop any region it has.
				if ((t_old_long & WS_EX_LAYERED) != 0 && GetShape() == nil)
					OXTWin32DropWindowRegion((HWND)m_handle -> handle . window);
			}
		}

		if (t_old_window != NULL)
		{
			uint32_t t_style, t_ex_style;
			GetStyle(t_style, t_ex_style);

			// MW-2006-07-27: [[ Bug 3690 ]] - Make sure layered attribute is set if we need it
			t_ex_style = (t_ex_style & ~WS_EX_LAYERED) | (t_new_long & WS_EX_LAYERED);

			// OXT-Beyond: the new window is where the old one is. (It was
			// made with the stack's rect for the screen's. On a screen that
			// scales, or with a scaleFactor, a stack that a script made
			// translucent was in another place then, with another size)
			OXTRectangle t_content;
			t_content = OXTscreen->logicaltoscreenrect(m_stack.view_getrect());
			RECT t_rect;
			t_rect = getwrect(t_content, t_style, t_ex_style);

			Bool t_is_xp_menu;
			t_is_xp_menu = (m_stack.getrealmode() == WM_PULLDOWN || m_stack.getrealmode() == WM_POPUP || m_stack.getrealmode() == WM_CASCADE) && (OXTThemeGetCurrent() && OXTThemeGetCurrent()->getthemeid() == LF_NATIVEWIN);

            OXTAutoStringRefAsWString t_window_name;
            OXTOrTellScript(t_window_name.Lock(OXTNameGetString(m_stack.getname())));
            m_handle -> handle . window = (OXTSysWindowHandle)CreateWindowExW(t_ex_style, OXT_WIN_CLASS_NAME_W, *t_window_name, t_style | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, t_rect . left, t_rect . top, t_rect . right - t_rect . left, t_rect . bottom - t_rect . top, NULL, NULL, OXThInst, NULL);
			
			//-- tperry 11th October 2025
			// Apply dark mode to window title bar based on systemAppearance
			OXTSystemAppearance t_appearance;
			OXTscreen->getsystemappearance(t_appearance);
			OXTWin32SetWindowDarkMode((HWND)m_handle->handle.window, t_appearance == kOXTSystemAppearanceDark);
			
			// MW-2010-10-22: [[ Bug 8151 ]] Make sure we update the title string.
			DoSetTitle(m_stack.getwindowtitle());

			SetWindowLongPtrA((HWND)m_handle->handle.window, GWLP_USERDATA, m_stack.getrealmode());
			
			if (m_stack.getflag(F_DECORATIONS) && !(m_stack.getdecorations() & WD_SHAPE) && !(m_stack.getdecorations() & WD_CLOSE))
				EnableMenuItem(GetSystemMenu((HWND)m_handle->handle.window, False), SC_CLOSE, MF_BYCOMMAND | MF_GRAYED);
		
			if (HasSharpShape())
			{
				HRGN t_region;
				t_region = (HRGN)GetShape() -> handle;
				OXTWin32RegionOffset(t_region, t_content . x - t_rect . left, t_content . y - t_rect . top);
				OXTRegionSetAsWindowShape(t_region, m_handle->handle.window);

				// The window now owns the region.
				GetShape() -> handle = nil;
			}

			RevokeDragDrop(t_old_window);
			CoLockObjectExternal(m_drop_target, FALSE, TRUE);
			m_drop_target -> setstack(NULL);

			m_drop_target -> setstack(&m_stack);
			CoLockObjectExternal(m_drop_target, TRUE, TRUE);
			RegisterDragDrop((HWND)m_handle -> handle . window, m_drop_target);

			SetWindowPos((HWND)m_handle -> handle . window, t_old_window, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOREDRAW | SWP_NOSENDCHANGING | SWP_NOSIZE | SWP_SHOWWINDOW);

			// Reattach any native layers on this stack
			OXTNativeLayerReattachVisitor t_visitor;
			m_stack.visit_children(kOXTObjectVisitorRecursive | kOXTObjectVisitorHeirarchical, 0, &t_visitor);
		}

		// (One that is layered isn't seen before it is given this)
		if ((t_new_long & WS_EX_LAYERED) != 0)
			SetLayeredWindowAttributes((HWND)m_handle -> handle . window, 0, p_level, LWA_ALPHA);

		if (t_old_window != NULL)
		{
			RedrawWindow((HWND)m_handle -> handle . window, NULL, NULL, RDW_INVALIDATE | RDW_FRAME | RDW_UPDATENOW);

			// OXT-Beyond: a window that stops being translucent and was the
			// active one hands that to its replacement before it goes, so the
			// stack stays active. Destroyed while active, it left Windows to
			// pick the next window, which could be another application's or
			// none of this one's: the stacks were suspended and resumed, and
			// a script answering that ran as if the user had switched away
			// and back (the IDE's menubar then showed the topStack, a stack
			// hidden by its own openStack script, at startup). Activation
			// moving between the stack's own two windows sends no message:
			// the old one is no longer the stack's, and the stack was never
			// suspended.
			if ((t_new_long & WS_EX_LAYERED) == 0 && GetActiveWindow() == t_old_window)
				SetActiveWindow((HWND)m_handle -> handle . window);

			DestroyWindow(t_old_window);
		}
	}
}

void OXTWindowsStackWindow::FreeShapeHandle(OXTWindowShape& x_shape)
{
	// If the mask is sharp, delete the region; otherwise
	// handle might be a pixmap.
	if (x_shape . is_sharp)
		OXTWin32RegionDestroy((HRGN)x_shape . handle);
	else if (x_shape . handle != nil)
		DeleteObject((HBITMAP)x_shape . handle);
}

OXTStackWindow *OXTStackWindow::Create(OXTStack& p_stack)
{
	return new (nothrow) OXTWindowsStackWindow(p_stack);
}

void OXTWindowsStackWindow::Make(void)
{
	if (!OXTStartupHasUI())
		return;

	uint32_t wstyle, exstyle;
	m_stack.loadwindowshape();
	GetStyle(wstyle, exstyle);
	RECT wrect ;

	// IM-2013-09-23: [[ FullscreenMode ]] Don't change stack rect if fullscreen
	/* CODE DELETED */

	OXTRectangle t_rect;
	// IM-2014-01-16: [[ StackScale ]] Use scaled view rect as window size
	t_rect = m_stack.view_getrect();

	// IM-2014-01-28: [[ HiDPI ]] Convert logical to screen coords
	t_rect = OXTscreen->logicaltoscreenrect(t_rect);

	wrect = getwrect(t_rect, wstyle, exstyle);
	LONG x = wrect.left;
	LONG y = wrect.top;
	LONG width = wrect.right - wrect.left;
	LONG height = wrect.bottom - wrect.top;
	if (m_stack.getflag(F_WM_PLACE) && !m_stack.getstate(CS_BEEN_MOVED))
		x = CW_USEDEFAULT;
	m_handle = new (nothrow) _Drawable;
	m_handle->type = DC_WINDOW;
	m_handle->handle.window = 0; // protect against creation callbacks

	// MW-2011-02-15: [[ Bug 9396 ]] Tooltips should have a shadow on Windows.
	// IM-2015-03-12: [[ WidgetPopup ]] Disable dropshadow for non-opaque stacks.
	Boolean isxpmenu = (m_stack.getrealmode() == WM_PULLDOWN || m_stack.getrealmode() == WM_POPUP || m_stack.getrealmode() == WM_CASCADE || m_stack.getrealmode() == WM_TOOLTIP) \
	                   && (OXTThemeGetCurrent() && OXTThemeGetCurrent()->getthemeid() == LF_NATIVEWIN) && m_stack.isopaque();

	// MW-2012-09-07: [[ Bug 10368 ]] If the 'no-shadow' bit is set, then we don't
	//   want to use the menu class.
	if (m_stack.getflag(F_DECORATIONS) && (m_stack.getdecorations() & WD_NOSHADOW) != 0)
		isxpmenu = False;

	HWND t_parenthwnd = NULL;

        OXTAutoStringRefAsWString t_window_name;
        OXTOrTellScript(t_window_name.Lock(OXTNameGetString(m_stack.getname())));
        m_handle -> handle . window = (OXTSysWindowHandle)CreateWindowExW(exstyle, OXT_WIN_CLASS_NAME_W, *t_window_name, wstyle | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, x, y, width, height,
                                                                       t_parenthwnd, NULL, OXThInst, NULL);
	
	//-- tperry 11th October 2025
	// Apply dark mode to window title bar based on systemAppearance
	OXTSystemAppearance t_appearance2;
	OXTscreen->getsystemappearance(t_appearance2);
	OXTWin32SetWindowDarkMode((HWND)m_handle->handle.window, t_appearance2 == kOXTSystemAppearanceDark);

	SetWindowLongPtrA((HWND)m_handle->handle.window, GWLP_USERDATA, m_stack.getrealmode());
	
	if (m_stack.getflag(F_DECORATIONS) && !(m_stack.getdecorations() & WD_SHAPE) && !(m_stack.getdecorations() & WD_CLOSE))
		EnableMenuItem(GetSystemMenu((HWND)m_handle->handle.window, False), SC_CLOSE, MF_BYCOMMAND | MF_GRAYED);

	if (HasSharpShape())
	{
		HRGN t_region;
		t_region = (HRGN)GetShape() -> handle;
		OXTWin32RegionOffset(t_region, t_rect . x - wrect . left, t_rect . y - wrect . top);
		OXTRegionSetAsWindowShape(t_region, m_handle->handle.window);

		// The window now owns the region.
		GetShape() -> handle = nil;
	}

	if ((GetShape() == NULL || HasSharpShape()) && (exstyle & WS_EX_LAYERED) != 0)
		SetOpacity(m_stack.getopacity());
	// OXT-Beyond: the opacity the window has, given above or opaque as
	// it was made (OXTStack::SetBlendLevel). A window with a shape that
	// has an alpha channel is composited, and keeps what it had
	if (GetShape() == NULL || HasSharpShape())
		SetBlendLevel(m_stack.getblendlevel());
	
	// IM-2014-01-28: [[ HiDPI ]] Initialize window backing scale to the system DPI
	// TODO - Windows 8 implementation will require getting the appropriate per-window value
	m_stack.view_setbackingscale(OXTWin32GetLogicalToScreenScale());
}

void OXTWindowsStackWindow::UpdateStyle(void)
{
	if (!m_stack.getopened() || !OXTStartupHasUI() || m_handle == DNULL)
		return;
	OXTStack *sptr = OXTDefaultStackGet() == &m_stack ? OXTTopStackGet() : OXTDefaultStackGet();
	if (sptr != NULL && sptr != &m_stack && sptr->getw() != DNULL
	        && GetWindowLongA((HWND)m_handle->handle.window, 0) == 0)
		SetWindowLongA((HWND)m_handle->handle.window, 0, HandleToLong(sptr->getw()->handle.window));
}

void OXTWindowsStackWindow::GetFrame(OXTRectangle& r_content, OXTRectangle& r_frame) const
{
	RECT wrect;
	GetWindowRect((HWND)m_handle->handle.window, &wrect);
	r_frame = OXTscreen->screentologicalrect(OXTRectangleFromWin32RECT(wrect));
	r_content = GetContentRect();
}

OXTRectangle OXTWindowsStackWindow::GetContentRect(void) const
{
	RECT t_rect = {};
	GetClientRect((HWND)m_handle->handle.window, &t_rect);
	POINT t_origin;
	t_origin.x = t_rect.left;
	t_origin.y = t_rect.top;
	ClientToScreen((HWND)m_handle->handle.window, &t_origin);

	// IM-2014-01-28: [[ HiDPI ]] Convert screen to logical coords
	return OXTscreen->screentologicalrect(OXTRectangleMake(t_origin.x, t_origin.y, t_rect.right - t_rect.left, t_rect.bottom - t_rect.top));
}

// IM-2013-09-23: [[ FullscreenMode ]] Factor out device-specific window sizing
void OXTWindowsStackWindow::SetRect(const OXTRectangle &p_rect)
{
	uint32_t wstyle, exstyle;
	GetStyle(wstyle, exstyle);

	// IM-2014-01-28: [[ HiDPI ]] Convert logical to screen coords
	RECT newrect = getwrect(OXTscreen->logicaltoscreenrect(p_rect), wstyle, exstyle);
	RECT wrect;
	GetWindowRect((HWND)m_handle->handle.window, &wrect);

	// OXT-Beyond: (the window's rect was compared with the one for what is in
	// it. A stack that was given its effective rect stayed where it was)
	if (!EqualRect(&wrect, &newrect))
	{
		m_stack.setstate(true, CS_NO_CONFIG);
		MoveWindow((HWND)m_handle->handle.window, newrect.left, newrect.top,
				   newrect.right - newrect.left, newrect.bottom - newrect.top, True);
		m_stack.setstate(false, CS_NO_CONFIG);
	}
}

void OXTWindowsStackWindow::Constrain(intptr_t lp)
{
	uint32_t wstyle, exstyle;
	GetStyle(wstyle, exstyle);

	// IM-2014-05-27: [[ Bug 12462 ]] Convert stack rect to screen coords
	OXTRectangle t_rect;
	t_rect = OXTscreen->logicaltoscreenrect(m_stack.getrect());

	RECT wrect = getwrect(t_rect, wstyle, exstyle);
	int4 dx = wrect.right - wrect.left - t_rect.width;
	int4 dy = wrect.bottom - wrect.top - t_rect.height;
	LPMINMAXINFO mmptr = (LPMINMAXINFO)lp;
	OXTDisplay t_display;
	if (!OXTscreen -> getnearestdisplay(m_stack.getrect(), t_display))
		return;
	OXTGFloat t_screenPixelScale = t_display . pixel_scale;

	// AB-2018-10-23: We no longer support Windows 98 -> remove clamping
	mmptr -> ptMinTrackSize . x = m_stack.getminwidth() * t_screenPixelScale + dx;
	mmptr -> ptMinTrackSize . y = m_stack.getminheight() * t_screenPixelScale + dy;
	mmptr -> ptMaxTrackSize . x = m_stack.getmaxwidth() * t_screenPixelScale + dx;
	mmptr -> ptMaxTrackSize . y = m_stack.getmaxheight() * t_screenPixelScale + dy;

	if (m_stack.getrealmode() < WM_MODAL)
	{
		OXTRectangle t_workarea, t_viewport;
		const OXTRectangle& t_bounds = OXTInterfaceWindowSettings() . bounding_rect;
		if (OXTU_point_in_rect(t_display . workarea, t_bounds . x, t_bounds . y))
			t_workarea = OXTU_intersect_rect(t_bounds, t_display . workarea);
		else
			t_workarea = t_display . workarea;
		t_viewport = t_display . viewport;

		if (!OXTU_equal_rect(t_workarea, t_display . workarea))
			OXTU_reduce_rect(t_workarea, -dx / 2);

		// IM-2014-05-27: [[ Bug 12462 ]] Convert screen rects to screen coords
		t_workarea = OXTscreen->logicaltoscreenrect(t_workarea);
		t_viewport = OXTscreen->logicaltoscreenrect(t_viewport);

		// OXT-Beyond: with the scale of the screen, too. Without it a stack with a maxWidth of 600
		// became no wider than 400 when it was maximized at 150 percent.
		mmptr -> ptMaxSize . x = OXTU_min(int4(mmptr -> ptMaxTrackSize . x), int4(t_workarea . width));
		mmptr -> ptMaxSize . y = OXTU_min(int4(mmptr -> ptMaxTrackSize . y), int4(t_workarea . height));
		mmptr -> ptMaxPosition . x = t_workarea . x - t_viewport . x;
		mmptr -> ptMaxPosition . y = t_workarea . y - t_viewport . y;
	}
}

void OXTWindowsStackWindow::SetEnabled(bool p_enable)
{
	EnableWindow((HWND)m_handle -> handle . window, p_enable);
}

void OXTWindowsStackWindow::UpdateIgnoresMouse(void)
{
	// OXT-Beyond: a stack that is not open has no window, nor has any stack of
	//   an engine that was started with -ui. The style is made from the
	//   property when the window is.
	if (m_handle == NULL)
		return;

	uint32_t t_window_style_ex;
	uint32_t t_window_style;
	
	GetStyle(t_window_style, t_window_style_ex);
	
	// (getw() has none for a stack that is closed or minimized, though it keeps its window)
	SetWindowLongA((HWND)m_handle -> handle . window, GWL_EXSTYLE, t_window_style_ex);

	// (A window that is layered isn't seen before it is given its opacity. What
	// is composited has that in its picture)
	if ((t_window_style_ex & WS_EX_LAYERED) != 0 && m_stack.isopaque() && (GetShape() == NULL || HasSharpShape()))
		SetLayeredWindowAttributes((HWND)m_handle -> handle . window, 0, m_stack.getopacity(), LWA_ALPHA);
}

////////////////////////////////////////////////////////////////////////////////

// MW-2007-07-05: [[ Bug 471 ]] Modal/Sheets do not enable/disable windows correctly.
void OXTWindowsStackWindow::DoOpen(bool p_override)
{
	static_cast<OXTScreenDC *>(OXTscreen)->WindowOpens((HWND)m_handle->handle.window);

	if (p_override)
		ShowWindow((HWND)m_handle->handle.window, SW_SHOWNA);
	else
		// CW-2015-09-28: [[ Bug 15873 ]] If the stack state is iconic, restore the window minimised.
		if (m_stack.getstate(CS_ICONIC))
			ShowWindow((HWND)m_handle->handle.window, SW_SHOWMINIMIZED);
		else if (IsIconic((HWND)m_handle->handle.window))
			ShowWindow((HWND)m_handle->handle.window, SW_RESTORE);
		else 
			ShowWindow((HWND)m_handle->handle.window, SW_SHOW);

	if (m_stack.getmode() == WM_SHEET || m_stack.getmode() == WM_MODAL)
		OXTOpenStacksEnableForModal(m_handle, false);
}

// MW-2007-07-05: [[ Bug 471 ]] Modal/Sheets do not enable/disable windows correctly.
void OXTWindowsStackWindow::DoClose(void)
{
	static_cast<OXTScreenDC *>(OXTscreen)->WindowCloses((HWND)m_handle->handle.window);

	// If we are a sheet or a modal dialog we need to ensure we enable the right windows
	// and activate the next obvious window.
	if (m_stack.getmode() == WM_SHEET || m_stack.getmode() == WM_MODAL)
	{
		// By default we will activate the (sheet's) parent...
		OXTStack *t_parent;
		t_parent = OXTdispatcher -> findstackd(m_stack.getparentwindow());

		// However modals do not a have a parent so we search...
		OXTStack *t_visual_parent;
		if (t_parent == NULL || !t_parent -> isvisible() || t_parent -> getwindow() == NULL)
		{
			t_visual_parent = NULL;

			// Iterate through the open stacks from top to bottom...
			for (uindex_t i = 0; i < OXTOpenStacksGetCount() && t_visual_parent == NULL; i++)
			{
				// Ignore the stack we are closing...
				OXTStack *t_other_stack = OXTOpenStacksGet(i);
				if (t_other_stack == &m_stack)
					continue;

				// The stack should be activated if either:
				//   . it is a MODAL dialog, or
				//   . it is a SHEET dialog that has a MODAL in its ancestry
				//   . it has the topstack in its ancestry
				OXTStack *t_parent;
				t_parent = t_other_stack;
				while(t_parent != NULL)
				{
					if (t_parent -> isvisible() && t_parent -> getwindow() != NULL)
					{
						if (t_parent -> getmode() == WM_MODAL || t_parent == OXTTopStackGet())
						{
							t_visual_parent = t_other_stack;
							break;
						}
					}

					t_parent = OXTdispatcher -> findstackd(t_parent -> getparentwindow());
				}
			}
		}
		else
			t_visual_parent = t_parent;
		
		// Ask the stacklist to iterate through and enable/disable windows as appropriate
		OXTOpenStacksEnableForModal(m_handle, true);

		// If the dialog is the active window then we have to ensure we activate
		// the next one in the chain - but atomically to stop window flicker!
		//
		// Here if t_parent_stack is NULL it means that there is no sensible
		// stack for us to fall back to. Therefore, we just fall through to
		// the default behaviour of just hiding the window.
		//
		if (GetActiveWindow() == (HWND)m_handle -> handle . window && t_visual_parent != NULL)
		{
			HDWP t_dwp;
			t_dwp = BeginDeferWindowPos(2);
			DeferWindowPos(t_dwp, (HWND)m_handle -> handle . window, NULL, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_HIDEWINDOW);
			DeferWindowPos(t_dwp, (HWND)t_visual_parent -> getwindow() -> handle . window, GetWindow((HWND)m_handle -> handle . window, GW_HWNDPREV), 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE);
			EndDeferWindowPos(t_dwp);
			return;
		}
	}
	
	ShowWindow((HWND)m_handle->handle.window, SW_HIDE);
}

void OXTWindowsStackWindow::DoRaise(void)
{
	SetWindowPos((HWND)m_handle->handle.window, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void OXTWindowsStackWindow::DoIconify(void)
{
	ShowWindow((HWND)m_handle->handle.window, SW_MINIMIZE);
}

void OXTWindowsStackWindow::DoUniconify(void)
{
	ShowWindow((HWND)m_handle->handle.window, SW_RESTORE);
}

// MW-2007-07-09: [[ Bug 3226 ]] Updated to convert UTF-8 title to appropriate
//   encoding.
// MW-2008-07-22: [[ Bug 6235 ]] Make sure we deassociate any players temporarily
//   around the SetWindowText call. Failing to do this causes the call to only
//   set the first character as its treated as partially non-Unicode.
// MW-2008-09-01: [[ Bug 6235 ]] Unfortunately my nifty association/deassociation
//   logic doesn't work :o(. Therefore I'm removing this for now and have instead
//   added a bit to 'revRuntimeBehaviour' which allows turning off creation of
//   unicode windows.
void OXTWindowsStackWindow::DoSetTitle(OXTStringRef p_title)
{
	if (IsWindowUnicode((HWND)m_handle -> handle . window))
	{
		// If the name begins with an RTL character, force windows to interpret
        // it as such by pre-pending an RTL embedding (RTL) control.
        OXTAutoStringRef t_title;
        if (OXTBidiFirstStrongIsolate(p_title, 0) != 0)
        {
            if (!OXTStringMutableCopy(p_title, &t_title) ||
                !OXTStringPrependChar(*t_title, 0x202B))
            {
                OXTNoMemoryTellScript();
                return;
            }
        }
        else
        {
            t_title = p_title;
        }
        
        OXTAutoStringRefAsWString t_title_w;
		if (!t_title_w . Lock(*t_title))
		{
			OXTNoMemoryTellScript();
			return;
		}
		SetWindowTextW((HWND)m_handle -> handle . window, *t_title_w);
	}
	else
	{
		OXTAutoStringRefAsCString t_title_a;
		if (!t_title_a . Lock(p_title))
		{
			OXTNoMemoryTellScript();
			return;
		}
		SetWindowTextA((HWND)m_handle->handle.window, *t_title_a);
	}
}

void OXTWin32SetCursor(OXTCursorRef p_cursor)
{
	if (p_cursor == nil || p_cursor -> kind == kOXTCursorNone)
		SetCursor(NULL);
	else if (p_cursor -> kind == kOXTCursorStandard)
		SetCursor(LoadCursorA(nil, p_cursor -> standard));
	else
		SetCursor(p_cursor -> custom);
}

void OXTWindowsStackWindow::DoSetCursor(OXTCursorRef p_cursor)
{
	OXTWin32SetCursor(p_cursor);
}

void OXTWindowsStackWindow::DoTakeKeyboard(void)
{
	SetFocus((HWND)m_handle->handle.window);
}

void OXTWindowsStackWindow::DoDestroy(void)
{
	DestroyWindow((HWND)m_handle->handle.window);
	delete m_handle;
}

////////////////////////////////////////////////////////////////////////////////

// The main window of the program that has this engine in it (the main_window_callback of its
// options) takes no mouse and no keys while a stack has a window on the screen, and is the
// owner of that.

void OXTScreenDC::WindowOpens(HWND p_window)
{
	OXTMainWindowCallback t_main_window_callback = X_get_screen_options().main_window_callback;
	if (t_main_window_callback == nullptr || IsWindowVisible(p_window))
		return;

	OXTAssert(m_main_window_depth < INT_MAX - 1);
	m_main_window_depth += 1;
	if (m_main_window_depth == 1)
	{
		m_main_window_current = (HWND)t_main_window_callback();
		EnableWindow(m_main_window_current, False);
	}
	SetWindowLongPtr(p_window, GWLP_HWNDPARENT, (LONG_PTR)m_main_window_current);
}

void OXTScreenDC::WindowCloses(HWND p_window)
{
	if (X_get_screen_options().main_window_callback == nullptr || !IsWindowVisible(p_window))
		return;

	OXTAssert(m_main_window_depth > 0);
	m_main_window_depth -= 1;
	if (m_main_window_depth == 0 && m_main_window_current != nullptr)
	{
		EnableWindow(m_main_window_current, True);
		m_main_window_current = nullptr;
	}
}

////////////////////////////////////////////////////////////////////////////////

uintptr_t OXTScreenDC::dtouint(Drawable d)
{
	if (d == DNULL)
		return 0;
	else
		if (d->type == DC_WINDOW)
			return (uintptr_t)(d->handle.window);
		else
			return (uintptr_t)(d->handle.pixmap);
}

Boolean OXTScreenDC::uinttowindow(uintptr_t id, Window &w)
{
	w = new (nothrow) _Drawable;
	w->type = DC_WINDOW;
	w->handle.window = (OXTSysWindowHandle)id;
	return True;
}

void OXTScreenDC::bringprogramtofront(void)
{
	SetForegroundWindow(getinvisiblewindow());
}

// How much room the title bar of a window needs, for what brings one back to the screen
#define WM_TITLE_HEIGHT 16

void OXTScreenDC::platform_boundrect(OXTRectangle &rect, Boolean title, Window_mode m, Boolean resizable)
{
	OXTRectangle srect;

	if (m >= WM_MODAL)
	{
		OXTDisplay t_display;
		if (!getnearestdisplay(rect, t_display))
			return;
		srect = t_display . workarea;
	}
	else
		srect = OXTInterfaceWindowSettings() . bounding_rect;

	// IM-2014-01-28: [[ HiDPI ]] Don't scale to screen coords here
	/* CODE REMOVED */

	// TODO - This section needs to be revised as using a hardcoded titlebar size will give the wrong results

	if (rect.x < srect.x)
		rect.x = srect.x;
	else if (rect.x + rect.width > srect.x + srect.width)
		rect.x = OXTU_max(srect.x, srect.x + srect.width - rect.width);
	int2 top = title ? WM_TITLE_HEIGHT : 0;
	srect.y += top;
	srect.height -= top;
	if (rect.y < srect.y)
		rect.y = srect.y;
	else if (rect.y + rect.height > srect.y + srect.height)
		rect.y = OXTU_max(srect.y, srect.y + srect.height - rect.height);
}
