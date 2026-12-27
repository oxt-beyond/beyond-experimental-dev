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
#include "mctheme.h"
#include "mode.h"
#include "globals.h"
#include "startup.h"
#include "interface-settings.h"
#include "region.h"
#include "redraw.h"

#include "w32-appearance.h"
#include "w32dc.h"
#include "dskstack.h"
#include "w32dnd.h"

#include "resolution.h"

#include "graphics_util.h"

////////////////////////////////////////////////////////////////////////////////

extern MCGFloat MCWin32GetLogicalToScreenScale(void);

extern void MCWin32RegionDestroy(HRGN p_region);
extern bool MCWin32RegionOffset(HRGN p_region, int32_t p_dx, int32_t p_dy);
extern bool MCRegionSetAsWindowShape(HRGN region, MCSysWindowHandle window);

////////////////////////////////////////////////////////////////////////////////

static inline MCRectangle MCRectangleFromWin32RECT(const RECT &p_rect)
{
	return MCRectangleMake(p_rect.left, p_rect.top, p_rect.right - p_rect.left, p_rect.bottom - p_rect.top);
}

void MCWin32GetWindowStyle(const MCWindowTraits& p_traits, uint32_t& r_style, uint32_t& r_ex_style)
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

void MCStack::getstyle(uint32_t &wstyle, uint32_t &exstyle)
{
	MCWin32GetWindowStyle(getwindowtraits(), wstyle, exstyle);
}

static RECT getwrect(MCRectangle rect, DWORD wstyle, DWORD exstyle)
{
	RECT wrect;
	wrect.left = rect.x;
	wrect.top = rect.y;
	wrect.right = rect.x + rect.width;
	wrect.bottom = rect.y + rect.height;
	AdjustWindowRectEx(&wrect, wstyle, False, exstyle);
	return wrect;
}

struct MCNativeLayerReattachVisitor : public MCObjectVisitor
{
public:
	virtual bool OnObject(MCObject *p_control)
	{
		MCNativeLayer *t_layer;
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
// style was different (see MCStack::setopacity). Only for a window without
// a windowShape, whose region is the stack's own. Nothing else about the
// window changes: a frame recalculation (SWP_FRAMECHANGED) here was seen to
// ADD such a region on Windows Server 2022 (the CI runners), so there is
// none.
static void MCWin32DropWindowRegion(HWND p_window)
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
void MCStack::setopacity(uint1 p_level)
{
	// If the stack is not ours to open, then we do nothing ('runtime' mode/remoteable
	// window).
	if (!MCModeMakeLocalWindows())
		return;

	// Do nothing if not NT
	if (MCOSVersionGetCurrent() < MCOSVersionMake(5,0,0))
		return;

	if (!isopaque() || m_window_shape != NULL && !m_window_shape -> is_sharp)
		composite();
	else if (window != NULL)
	{
		HWND t_old_window;
		t_old_window = NULL;

		DWORD t_old_long, t_new_long;
		t_old_long = GetWindowLong((HWND)window -> handle . window, GWL_EXSTYLE);

		// (A window that lets the mouse through is layered for that)
		if (p_level == 255 && !getextendedstate(ECS_IGNORE_MOUSE_EVENTS))
			t_new_long = t_old_long & ~WS_EX_LAYERED;
		else
			t_new_long = t_old_long | WS_EX_LAYERED;

		if (t_new_long != t_old_long)
		{
			bool t_visible;
			t_visible = IsWindowVisible((HWND)window -> handle . window) != FALSE;
			if (t_visible && (t_new_long & WS_EX_LAYERED) != 0)
				t_old_window = (HWND)window -> handle . window;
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
			else if (t_visible && (t_old_long & WS_EX_LAYERED) != 0 && m_window_shape == nil &&
					 (GetWindowLong((HWND)window -> handle . window, GWL_STYLE) & WS_CAPTION) == WS_CAPTION &&
					 !IsIconic((HWND)window -> handle . window) && !IsZoomed((HWND)window -> handle . window))
				t_old_window = (HWND)window -> handle . window;
			else
			{
				SetWindowLong((HWND)window -> handle . window, GWL_EXSTYLE, t_new_long);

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
				if ((t_old_long & WS_EX_LAYERED) != 0 && m_window_shape == nil)
					MCWin32DropWindowRegion((HWND)window -> handle . window);
			}
		}

		if (t_old_window != NULL)
		{
			uint32_t t_style, t_ex_style;
			getstyle(t_style, t_ex_style);

			// MW-2006-07-27: [[ Bug 3690 ]] - Make sure layered attribute is set if we need it
			t_ex_style = (t_ex_style & ~WS_EX_LAYERED) | (t_new_long & WS_EX_LAYERED);

			// OXT-Beyond: the new window is where the old one is. (It was
			// made with the stack's rect for the screen's. On a screen that
			// scales, or with a scaleFactor, a stack that a script made
			// translucent was in another place then, with another size)
			MCRectangle t_content;
			t_content = MCscreen->logicaltoscreenrect(view_getrect());
			RECT t_rect;
			t_rect = getwrect(t_content, t_style, t_ex_style);

			Bool t_is_xp_menu;
			t_is_xp_menu = (mode == WM_PULLDOWN || mode == WM_POPUP || mode == WM_CASCADE) && (MCThemeGetCurrent() && MCThemeGetCurrent()->getthemeid() == LF_NATIVEWIN);

            MCAutoStringRefAsWString t_window_name;
            /* UNCHECKED */ t_window_name.Lock(MCNameGetString(getname()));
            window -> handle . window = (MCSysWindowHandle)CreateWindowExW(t_ex_style, MC_WIN_CLASS_NAME_W, *t_window_name, t_style | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, t_rect . left, t_rect . top, t_rect . right - t_rect . left, t_rect . bottom - t_rect . top, NULL, NULL, MChInst, NULL);
			
			//-- tperry 11th October 2025
			// Apply dark mode to window title bar based on systemAppearance
			MCSystemAppearance t_appearance;
			MCscreen->getsystemappearance(t_appearance);
			MCWin32SetWindowDarkMode((HWND)window->handle.window, t_appearance == kMCSystemAppearanceDark);
			
			// MW-2010-10-22: [[ Bug 8151 ]] Make sure we update the title string.
			MCscreen -> setname(window, titlestring);

			SetWindowLongPtrA((HWND)window->handle.window, GWLP_USERDATA, mode);
			
			if (flags & F_DECORATIONS && !(decorations & WD_SHAPE) && !(decorations & WD_CLOSE))
				EnableMenuItem(GetSystemMenu((HWND)window->handle.window, False), SC_CLOSE, MF_BYCOMMAND | MF_GRAYED);
		
			if (m_window_shape != nil && m_window_shape -> is_sharp)
			{
				HRGN t_region;
				t_region = (HRGN)m_window_shape -> handle;
				MCWin32RegionOffset(t_region, t_content . x - t_rect . left, t_content . y - t_rect . top);
				MCRegionSetAsWindowShape(t_region, window->handle.window);

				// The window now owns the region.
				m_window_shape -> handle = nil;
			}

			RevokeDragDrop(t_old_window);
			CoLockObjectExternal(droptarget, FALSE, TRUE);
			droptarget -> setstack(NULL);

			droptarget -> setstack(this);
			CoLockObjectExternal(droptarget, TRUE, TRUE);
			RegisterDragDrop((HWND)window -> handle . window, droptarget);

			SetWindowPos((HWND)window -> handle . window, t_old_window, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOREDRAW | SWP_NOSENDCHANGING | SWP_NOSIZE | SWP_SHOWWINDOW);

			// Reattach any native layers on this stack
			MCNativeLayerReattachVisitor t_visitor;
			visit_children(kMCObjectVisitorRecursive | kMCObjectVisitorHeirarchical, 0, &t_visitor);
		}

		// (One that is layered isn't seen before it is given this)
		if ((t_new_long & WS_EX_LAYERED) != 0)
			SetLayeredWindowAttributes((HWND)window -> handle . window, 0, p_level, LWA_ALPHA);

		if (t_old_window != NULL)
		{
			RedrawWindow((HWND)window -> handle . window, NULL, NULL, RDW_INVALIDATE | RDW_FRAME | RDW_UPDATENOW);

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
				SetActiveWindow((HWND)window -> handle . window);

			DestroyWindow(t_old_window);
		}
	}
}

void MCStack::destroywindowshape()
{
	if (m_window_shape == nil)
		return;

	// (MCImage::makewindowshape has the data from malloc and the shape from MCMemoryNew)
	MCMemoryDeallocate(m_window_shape -> data);

	// If the mask is sharp, delete the region; otherwise
	// handle might be a pixmap.
	if (m_window_shape -> is_sharp)
		MCWin32RegionDestroy((HRGN)m_window_shape -> handle);
	else
	{
		HBITMAP t_bitmap = (HBITMAP)m_window_shape->handle;
		if (t_bitmap != nil)
			DeleteObject(t_bitmap);
	}

	MCMemoryDelete(m_window_shape);
	m_window_shape = nil;
}

void MCStack::realize()
{
	if (!MCStartupHasUI())
	{
		start_externals();
		return;
	}

	if (MCModeMakeLocalWindows())
	{
		uint32_t wstyle, exstyle;
		loadwindowshape();
		getstyle(wstyle, exstyle);
		RECT wrect ;

		// IM-2013-09-23: [[ FullscreenMode ]] Don't change stack rect if fullscreen
		/* CODE DELETED */

		MCRectangle t_rect;
		// IM-2014-01-16: [[ StackScale ]] Use scaled view rect as window size
		t_rect = view_getrect();

		// IM-2014-01-28: [[ HiDPI ]] Convert logical to screen coords
		t_rect = MCscreen->logicaltoscreenrect(t_rect);

		wrect = getwrect(t_rect, wstyle, exstyle);
		LONG x = wrect.left;
		LONG y = wrect.top;
		LONG width = wrect.right - wrect.left;
		LONG height = wrect.bottom - wrect.top;
		if (flags & F_WM_PLACE && !(state & CS_BEEN_MOVED))
			x = CW_USEDEFAULT;
		window = new (nothrow) _Drawable;
		window->type = DC_WINDOW;
		window->handle.window = 0; // protect against creation callbacks

		// MW-2011-02-15: [[ Bug 9396 ]] Tooltips should have a shadow on Windows.
		// IM-2015-03-12: [[ WidgetPopup ]] Disable dropshadow for non-opaque stacks.
		Boolean isxpmenu = (mode == WM_PULLDOWN || mode == WM_POPUP || mode == WM_CASCADE || mode == WM_TOOLTIP) \
		                   && (MCThemeGetCurrent() && MCThemeGetCurrent()->getthemeid() == LF_NATIVEWIN) && isopaque();

		// MW-2012-09-07: [[ Bug 10368 ]] If the 'no-shadow' bit is set, then we don't
		//   want to use the menu class.
		if (getflag(F_DECORATIONS) && (decorations & WD_NOSHADOW) != 0)
			isxpmenu = False;

		HWND t_parenthwnd = NULL;

        MCAutoStringRefAsWString t_window_name;
        /* UNCHECKED */ t_window_name.Lock(MCNameGetString(getname()));
        window -> handle . window = (MCSysWindowHandle)CreateWindowExW(exstyle, MC_WIN_CLASS_NAME_W, *t_window_name, wstyle | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, x, y, width, height,
                                                                       t_parenthwnd, NULL, MChInst, NULL);
		
		//-- tperry 11th October 2025
		// Apply dark mode to window title bar based on systemAppearance
		MCSystemAppearance t_appearance2;
		MCscreen->getsystemappearance(t_appearance2);
		MCWin32SetWindowDarkMode((HWND)window->handle.window, t_appearance2 == kMCSystemAppearanceDark);

		SetWindowLongPtrA((HWND)window->handle.window, GWLP_USERDATA, mode);
		
		if (flags & F_DECORATIONS && !(decorations & WD_SHAPE) && !(decorations & WD_CLOSE))
			EnableMenuItem(GetSystemMenu((HWND)window->handle.window, False), SC_CLOSE, MF_BYCOMMAND | MF_GRAYED);

		if (m_window_shape != nil && m_window_shape -> is_sharp)
		{
			HRGN t_region;
			t_region = (HRGN)m_window_shape -> handle;
			MCWin32RegionOffset(t_region, t_rect . x - wrect . left, t_rect . y - wrect . top);
			MCRegionSetAsWindowShape(t_region, window->handle.window);

			// The window now owns the region.
			m_window_shape -> handle = nil;
		}

		if ((m_window_shape == NULL || m_window_shape -> is_sharp) && (exstyle & WS_EX_LAYERED) != 0)
			setopacity(blendlevel * 255 / 100);
		// OXT-Beyond: the opacity the window has, given above or opaque as
		// it was made (MCStack::SetBlendLevel). A window with a shape that
		// has an alpha channel is composited, and keeps what it had
		if (m_window_shape == NULL || m_window_shape -> is_sharp)
			old_blendlevel = blendlevel;
	}
	
	// IM-2014-01-28: [[ HiDPI ]] Initialize window backing scale to the system DPI
	// TODO - Windows 8 implementation will require getting the appropriate per-window value
	view_setbackingscale(MCWin32GetLogicalToScreenScale());

	start_externals();
}

void MCStack::platform_openwindow(Boolean p_override)
{
	if (MCModeMakeLocalWindows())
		MCscreen -> openwindow(window, p_override);
}

void MCStack::setsizehints()
{
}

void MCStack::sethints()
{
	if (!opened || !MCStartupHasUI() || window == DNULL)
		return;
	MCStack *sptr = MCdefaultstackptr == this ? MCtopstackptr : MCdefaultstackptr;
	if (sptr != NULL && sptr != this && sptr->getw() != DNULL
	        && GetWindowLongA((HWND)window->handle.window, 0) == 0)
		SetWindowLongA((HWND)window->handle.window, 0, (LONG)sptr->getw()->handle.window);
}

bool MCStack::view_platform_dirtyviewonresize() const
{
	return false;
}

void MCStack::view_platform_getframe(MCRectangle& r_content, MCRectangle& r_frame) const
{
	RECT wrect;
	GetWindowRect((HWND)window->handle.window, &wrect);
	r_frame = MCscreen->screentologicalrect(MCRectangleFromWin32RECT(wrect));
	MCscreen->platform_getwindowgeometry(window, r_content);
}

// IM-2013-09-23: [[ FullscreenMode ]] Factor out device-specific window sizing
void MCStack::view_platform_setgeom(const MCRectangle &p_rect)
{
	uint32_t wstyle, exstyle;
	getstyle(wstyle, exstyle);

	// IM-2014-01-28: [[ HiDPI ]] Convert logical to screen coords
	RECT newrect = getwrect(MCscreen->logicaltoscreenrect(p_rect), wstyle, exstyle);
	RECT wrect;
	GetWindowRect((HWND)window->handle.window, &wrect);

	// OXT-Beyond: (the window's rect was compared with the one for what is in
	// it. A stack that was given its effective rect stayed where it was)
	if (!EqualRect(&wrect, &newrect))
	{
		state |= CS_NO_CONFIG;
		MoveWindow((HWND)window->handle.window, newrect.left, newrect.top,
				   newrect.right - newrect.left, newrect.bottom - newrect.top, True);
		state &= ~CS_NO_CONFIG;
	}
}

void MCStack::constrain(intptr_t lp)
{
	uint32_t wstyle, exstyle;
	getstyle(wstyle, exstyle);

	// IM-2014-05-27: [[ Bug 12462 ]] Convert stack rect to screen coords
	MCRectangle t_rect;
	t_rect = MCscreen->logicaltoscreenrect(rect);

	RECT wrect = getwrect(t_rect, wstyle, exstyle);
	int4 dx = wrect.right - wrect.left - t_rect.width;
	int4 dy = wrect.bottom - wrect.top - t_rect.height;
	LPMINMAXINFO mmptr = (LPMINMAXINFO)lp;
	MCDisplay t_display;
	/* UNCHECKED */ MCscreen -> getnearestdisplay(rect, t_display);
	MCGFloat t_screenPixelScale = t_display . pixel_scale;

	// AB-2018-10-23: We no longer support Windows 98 -> remove clamping
	mmptr -> ptMinTrackSize . x = minwidth * t_screenPixelScale + dx;
	mmptr -> ptMinTrackSize . y = minheight * t_screenPixelScale + dy;
	mmptr -> ptMaxTrackSize . x = maxwidth * t_screenPixelScale + dx;
	mmptr -> ptMaxTrackSize . y = maxheight * t_screenPixelScale + dy;

	if (mode < WM_MODAL)
	{
		MCRectangle t_workarea, t_viewport;
		const MCRectangle& t_bounds = MCInterfaceWindowSettings() . bounding_rect;
		if (MCU_point_in_rect(t_display . workarea, t_bounds . x, t_bounds . y))
			t_workarea = MCU_intersect_rect(t_bounds, t_display . workarea);
		else
			t_workarea = t_display . workarea;
		t_viewport = t_display . viewport;

		if (!MCU_equal_rect(t_workarea, t_display . workarea))
			MCU_reduce_rect(t_workarea, -dx / 2);

		// IM-2014-05-27: [[ Bug 12462 ]] Convert screen rects to screen coords
		t_workarea = MCscreen->logicaltoscreenrect(t_workarea);
		t_viewport = MCscreen->logicaltoscreenrect(t_viewport);

		// OXT-Beyond: with the scale of the screen, too. Without it a stack with a maxWidth of 600
		// became no wider than 400 when it was maximized at 150 percent.
		mmptr -> ptMaxSize . x = MCU_min(int4(mmptr -> ptMaxTrackSize . x), int4(t_workarea . width));
		mmptr -> ptMaxSize . y = MCU_min(int4(mmptr -> ptMaxTrackSize . y), int4(t_workarea . height));
		mmptr -> ptMaxPosition . x = t_workarea . x - t_viewport . x;
		mmptr -> ptMaxPosition . y = t_workarea . y - t_viewport . y;
	}
}

// A stack that has never been opened has no window, and without a user
// interface (-ui) no stack has one; callers (players, native layers, launch)
// get nil instead of a crash.
MCSysWindowHandle MCStack::getrealwindow(void)
{
	if (window == nil)
		return nil;
	return window->handle.window;
}

void MCStack::enablewindow(bool p_enable)
{
	EnableWindow((HWND)window -> handle . window, p_enable);
}

// MERG-2014-06-02: [[ IgnoreMouseEvents ]] Stub for ignoreMouseEvents.
void MCStack::updateignoremouseevents(void)
{
	// OXT-Beyond: a stack that is not open has no window, nor has any stack of
	//   an engine that was started with -ui. The style is made from the
	//   property when the window is.
	if (window == NULL)
		return;

	uint32_t t_window_style_ex;
	uint32_t t_window_style;
	
	getstyle(t_window_style, t_window_style_ex);
	
	// (getw() has none for a stack that is closed or minimized, though it keeps its window)
	SetWindowLongA((HWND)window -> handle . window, GWL_EXSTYLE, t_window_style_ex);

	// (A window that is layered isn't seen before it is given its opacity. What
	// is composited has that in its picture)
	if ((t_window_style_ex & WS_EX_LAYERED) != 0 && isopaque() && (m_window_shape == NULL || m_window_shape -> is_sharp))
		SetLayeredWindowAttributes((HWND)window -> handle . window, 0, blendlevel * 255 / 100, LWA_ALPHA);
}

void MCStack::updatemodifiedmark(void)
{
}

// MERG-2015-10-12: [[ DocumentFilename ]] Stub for documentFilename.
void MCStack::updatedocumentfilename(void)
{
}

void MCStack::redrawicon(void)
{
}

////////////////////////////////////////////////////////////////////////////////

// MW-2007-07-05: [[ Bug 471 ]] Modal/Sheets do not enable/disable windows correctly.
void MCScreenDC::openwindow(Window w, Boolean override)
{
	// MW-2009-11-01: Do nothing if there is no window
	if (w == NULL)
		return;

	MCStack *t_stack;
	t_stack = MCdispatcher -> findstackd(w);

    // If there is a mainwindow callback then disable the mainwindow.
    MCMainWindowCallback t_main_window_callback = X_get_screen_options().main_window_callback;
    if (t_main_window_callback != NULL && !IsWindowVisible((HWND)w->handle.window))
    {
        MCAssert(m_main_window_depth < INT_MAX - 1);
        m_main_window_depth += 1;
        if (m_main_window_depth == 1)
        {
            m_main_window_current = (HWND)t_main_window_callback();
            EnableWindow(m_main_window_current, False);
        }
        SetWindowLongPtr((HWND)w->handle.window, GWLP_HWNDPARENT, (LONG_PTR)m_main_window_current);
    }

	if (override)
		ShowWindow((HWND)w->handle.window, SW_SHOWNA);
	else
		// CW-2015-09-28: [[ Bug 15873 ]] If the stack state is iconic, restore the window minimised.
		if (t_stack != NULL && t_stack -> getstate(CS_ICONIC))
			ShowWindow((HWND)w->handle.window, SW_SHOWMINIMIZED);
		else if (IsIconic((HWND)w->handle.window))
			ShowWindow((HWND)w->handle.window, SW_RESTORE);
		else 
			ShowWindow((HWND)w->handle.window, SW_SHOW);

	if (t_stack != NULL)
	{
		if (t_stack -> getmode() == WM_SHEET || t_stack -> getmode() == WM_MODAL)
			MCstacks -> enableformodal(w, False);
	}
}

// MW-2007-07-05: [[ Bug 471 ]] Modal/Sheets do not enable/disable windows correctly.
void MCScreenDC::closewindow(Window w)
{
	// MW-2009-11-01: Do nothing if there is no window
	if (w == NULL)
		return;

	MCStack *t_stack;
	t_stack = MCdispatcher -> findstackd(w);

    // If there is a mainwindow callback then re-enable the mainwindow if at
    // depth 1.
    if (X_get_screen_options().main_window_callback != nullptr && IsWindowVisible((HWND)w->handle.window))
    {
        MCAssert(m_main_window_depth > 0);
        m_main_window_depth -= 1;
        if (m_main_window_depth == 0 &&
            m_main_window_current != nullptr)
        {
            EnableWindow(m_main_window_current, True);
            m_main_window_current = nullptr;
        }
    }

	// If we are a sheet or a modal dialog we need to ensure we enable the right windows
	// and activate the next obvious window.
	if (t_stack != NULL && (t_stack -> getmode() == WM_SHEET || t_stack -> getmode() == WM_MODAL))
	{
		// By default we will activate the (sheet's) parent...
		MCStack *t_parent;
		t_parent = MCdispatcher -> findstackd(t_stack -> getparentwindow());

		// However modals do not a have a parent so we search...
		MCStack *t_visual_parent;
		if (t_parent == NULL || !t_parent -> isvisible() || t_parent -> getwindow() == NULL)
		{
			MCStacknode *t_node;
			t_node = MCstacks -> topnode();

			t_visual_parent = NULL;

			// Iterate through the open stacks from top to bottom...
			if (t_node != NULL)
			{
				do
				{
					// Ignore the stack we are closing...
					if (t_node -> getstack() != t_stack)
					{
						// The stack should be activated if either:
						//   . it is a MODAL dialog, or
						//   . it is a SHEET dialog that has a MODAL in its ancestry
						//   . it has the topstack in its ancestry
						MCStack *t_parent;
						t_parent = t_node -> getstack();
						while(t_parent != NULL)
						{
							if (t_parent -> isvisible() && t_parent -> getwindow() != NULL)
							{
								if (t_parent -> getmode() == WM_MODAL || t_parent == MCtopstackptr)
								{
									t_visual_parent = t_node -> getstack();
									break;
								}
							}

							t_parent = MCdispatcher -> findstackd(t_parent -> getparentwindow());
						}

						if (t_visual_parent != NULL)
							break;
					}

					t_node = t_node -> next();
				}
				while(t_node != MCstacks -> topnode());
			}
		}
		else
			t_visual_parent = t_parent;
		
		// Ask the stacklist to iterate through and enable/disable windows as appropriate
		MCstacks -> enableformodal(w, True);

		// If the dialog is the active window then we have to ensure we activate
		// the next one in the chain - but atomically to stop window flicker!
		//
		// Here if t_parent_stack is NULL it means that there is no sensible
		// stack for us to fall back to. Therefore, we just fall through to
		// the default behaviour of just hiding the window.
		//
		if (GetActiveWindow() == (HWND)w -> handle . window && t_visual_parent != NULL)
		{
			HDWP t_dwp;
			t_dwp = BeginDeferWindowPos(2);
			DeferWindowPos(t_dwp, (HWND)w -> handle . window, NULL, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_HIDEWINDOW);
			DeferWindowPos(t_dwp, (HWND)t_visual_parent -> getwindow() -> handle . window, GetWindow((HWND)w -> handle . window, GW_HWNDPREV), 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE);
			EndDeferWindowPos(t_dwp);
			return;
		}
	}
	
	ShowWindow((HWND)w->handle.window, SW_HIDE);
}

void MCScreenDC::destroywindow(Window &w)
{
	// MW-2009-11-01: Do nothing if there is no window
	if (w == NULL)
		return;

	DestroyWindow((HWND)w->handle.window);
	delete w;
	w = DNULL;
}

void MCScreenDC::raisewindow(Window w)
{
	// MW-2009-11-01: Do nothing if there is no window
	if (w == NULL)
		return;

	if (w != nil)
		SetWindowPos((HWND)w->handle.window, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

}

void MCScreenDC::iconifywindow(Window w)
{
	// MW-2009-11-01: Do nothing if there is no window
	if (w == NULL)
		return;

	ShowWindow((HWND)w->handle.window, SW_MINIMIZE);
}

void MCScreenDC::uniconifywindow(Window w)
{
	// MW-2009-11-01: Do nothing if there is no window
	if (w == NULL)
		return;

	ShowWindow((HWND)w->handle.window, SW_RESTORE);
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
void MCScreenDC::setname(Window w, MCStringRef newname)
{
	// MW-2009-11-01: Do nothing if there is no window
	if (w == NULL)
		return;

	if (IsWindowUnicode((HWND)w -> handle . window))
	{
		// If the name begins with an RTL character, force windows to interpret
        // it as such by pre-pending an RTL embedding (RTL) control.
        MCAutoStringRef t_newname;
        if (MCBidiFirstStrongIsolate(newname, 0) != 0)
        {
            /* UNCHECKED */ MCStringMutableCopy(newname, &t_newname);
            /* UNCHECKED */ MCStringPrependChar(*t_newname, 0x202B);
        }
        else
        {
            t_newname = newname;
        }
        
        MCAutoStringRefAsWString t_newname_w;
		/* UNCHECKED */ t_newname_w . Lock(*t_newname);
		SetWindowTextW((HWND)w -> handle . window, *t_newname_w);
	}
	else
	{
		MCAutoStringRefAsCString t_newname_a;
		/* UNCHECKED */ t_newname_a . Lock(newname);
		SetWindowTextA((HWND)w->handle.window, *t_newname_a);
	}
}

void MCScreenDC::setinputfocus(Window w)
{
	SetFocus((HWND)w->handle.window);
}

bool MCScreenDC::platform_getwindowgeometry(Window w, MCRectangle &drect)
{//get the client window's geometry in screen coord
	if (w == DNULL || w->handle.window == 0)
		return false;
	RECT wrect;
	GetClientRect((HWND)w->handle.window, &wrect);
	POINT p;
	p.x = wrect.left;
	p.y = wrect.top;
	ClientToScreen((HWND)w->handle.window, &p);

	MCRectangle t_rect;
	t_rect = MCRectangleMake(p.x, p.y, wrect.right - wrect.left, wrect.bottom - wrect.top);

	// IM-2014-01-28: [[ HiDPI ]] Convert screen to logical coords
	drect = screentologicalrect(t_rect);

	return true;
}

uintptr_t MCScreenDC::dtouint(Drawable d)
{
	if (d == DNULL)
		return 0;
	else
		if (d->type == DC_WINDOW)
			return (uintptr_t)(d->handle.window);
		else
			return (uintptr_t)(d->handle.pixmap);
}

Boolean MCScreenDC::uinttowindow(uintptr_t id, Window &w)
{
	w = new (nothrow) _Drawable;
	w->type = DC_WINDOW;
	w->handle.window = (MCSysWindowHandle)id;
	return True;
}

void MCScreenDC::bringprogramtofront(void)
{
	SetForegroundWindow(getinvisiblewindow());
}

// How much room the title bar of a window needs, for what brings one back to the screen
#define WM_TITLE_HEIGHT 16

void MCScreenDC::platform_boundrect(MCRectangle &rect, Boolean title, Window_mode m, Boolean resizable)
{
	MCRectangle srect;

	if (m >= WM_MODAL)
	{
		MCDisplay t_display;
		/* UNCHECKED */ getnearestdisplay(rect, t_display);
		srect = t_display . workarea;
	}
	else
		srect = MCInterfaceWindowSettings() . bounding_rect;

	// IM-2014-01-28: [[ HiDPI ]] Don't scale to screen coords here
	/* CODE REMOVED */

	// TODO - This section needs to be revised as using a hardcoded titlebar size will give the wrong results

	if (rect.x < srect.x)
		rect.x = srect.x;
	else if (rect.x + rect.width > srect.x + srect.width)
		rect.x = MCU_max(srect.x, srect.x + srect.width - rect.width);
	int2 top = title ? WM_TITLE_HEIGHT : 0;
	srect.y += top;
	srect.height -= top;
	if (rect.y < srect.y)
		rect.y = srect.y;
	else if (rect.y + rect.height > srect.y + srect.height)
		rect.y = MCU_max(srect.y, srect.y + srect.height - rect.height);
}
