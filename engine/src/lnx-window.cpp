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
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

// The window of a stack on Linux: how it is made, what the window manager is asked for
// it, and where it is

#include "lnxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "dispatch.h"
#include "stack.h"
#include "nomemory.h"
#include "stacklst.h"
#include "util.h"
#include "mode.h"
#include "globals.h"
#include "currentstacks.h"
#include "cursors.h"
#include "startup.h"
#include "interface-settings.h"
#include "inputstate.h"
#include "redraw.h"
#include "license.h"
#include "osspec.h"
#include "oxtbuild.h"

#include "lnxdc.h"
#include "lnx-window.h"

#include "resolution.h"

////////////////////////////////////////////////////////////////////////////////

// How long, in seconds, a window manager is given to do what it was asked for,
// or to put a window that was shown into its frame after its last word about it
#define WINDOW_ANSWER_LIMIT 2.0

// And how long it can take until its first word about a window that was shown. (Until then
// the window is not on the screen: it is the window manager that puts it there)
#define WINDOW_OPENING_LIMIT 10.0

// How long, in seconds, a window that was shown can be at the top left of the screen before
// it is in its place. One that stays there is believed to be there
#define WINDOW_PLACING_LIMIT 1.0

// How long, in seconds, a window manager has said nothing when it has done all it was asked
// for. The three that this was measured with answer within 5 milliseconds, and openbox shows
// for 150 how a window that is restored comes to its place
#define WINDOW_SILENCE 0.25

// A window manager that has reasons of its own for the size (one that tiles its
// windows) is not asked for ever
#define WINDOW_ASK_AGAIN_LIMIT 3

static bool is_same_place(const OXTRectangle& p_a, const OXTRectangle& p_b)
{
	return p_a.x == p_b.x && p_a.y == p_b.y;
}

static bool is_same_size(const OXTRectangle& p_a, const OXTRectangle& p_b)
{
	return p_a.width == p_b.width && p_a.height == p_b.height;
}

void OXTLinuxWindowRequests::ask(const OXTRectangle& p_wanted, const OXTRectangle& p_has, bool p_place, real8 p_now, bool& r_move, bool& r_resize)
{
	// The window can seem to have this place or size only because the window
	// manager has not come yet to what it was asked for last, which was another one
	OXTRectangle t_last;
	t_last = p_now < m_asked_until ? m_asked : p_has;

	r_move = p_place && (m_ask_always || !is_same_place(p_has, p_wanted) || !is_same_place(t_last, p_wanted));
	r_resize = m_ask_always || !is_same_size(p_has, p_wanted) || !is_same_size(t_last, p_wanted);
	m_ask_always = false;
	m_is_placed = p_place;
	m_rect = p_wanted;
	if (!r_move)
	{
		m_rect.x = t_last.x;
		m_rect.y = t_last.y;
	}
	if (!r_move && !r_resize)
		return;

	if (p_now >= OXTMax(m_asked_until, m_opening_until))
		forget();
	remember(t_last);
	remember(p_has);

	m_asked = m_rect;
	m_asked_until = p_now + WINDOW_ANSWER_LIMIT;
	m_is_answered = false;
	m_is_waiting = true;
	if (m_believed_at != 0)
		m_believed_at = p_now + WINDOW_SILENCE;
}

bool OXTLinuxWindowRequests::returns_to_screen()
{
	m_ask_always = m_was_shown;
	return m_was_shown;
}

void OXTLinuxWindowRequests::opens(real8 p_now)
{
	if (p_now >= m_asked_until)
		forget();
	m_was_shown = true;
	m_opening_until = p_now + WINDOW_OPENING_LIMIT;
	m_placing_until = m_is_placed ? p_now + WINDOW_PLACING_LIMIT : 0;
	m_asked_again = 0;
	m_is_answered = false;
	// The stack has its rect until the window manager says something about the window, or has
	// said nothing for some time. (openbox puts one that gets no decorations into its place
	// without a word. When the engine asked for that place too early, the stack was at the
	// top left of the screen from then on)
	doubt(p_now);
}

bool OXTLinuxWindowRequests::configured(const OXTRectangle& p_said, const OXTRectangle& p_has, real8 p_now, bool& r_move, bool& r_resize)
{
	r_move = r_resize = false;
	if (OXTU_equal_rect(p_said, m_rect) && !OXTU_equal_rect(p_has, m_rect))
	{
		doubt(p_now);
		return false;
	}

	const bool t_is_believed = m_is_believed;
	m_is_believed = false;
	const bool t_is_opening = p_now < m_opening_until;
	if (t_is_opening && !t_is_believed)
	{
		// The rest of its answers can take as long as the first one
		if (!m_is_answered && m_placing_until != 0)
			m_placing_until = p_now + WINDOW_PLACING_LIMIT;
		if (!m_is_old_full)
			m_opening_until = p_now + WINDOW_ANSWER_LIMIT;
		m_is_answered = true;
	}

	const bool t_is_place = is_same_place(p_has, m_asked);
	const bool t_is_size = is_same_size(p_has, m_asked);
	bool t_is_old_place = false, t_is_old_size = false;
	if (!t_is_believed && (t_is_opening || p_now < m_asked_until))
	{
		t_is_old_place = !t_is_place && is_old(p_has, false);
		t_is_old_size = !t_is_size && is_old(p_has, true);
	}

	if (t_is_old_size || (t_is_size && t_is_old_place))
	{
		doubt(p_now);
		if (t_is_opening && m_asked_again < WINDOW_ASK_AGAIN_LIMIT)
		{
			m_asked_again++;
			m_is_answered = false;
			r_move = t_is_old_place;
			r_resize = t_is_old_size;
		}
		return false;
	}

	if (!t_is_size)
	{
		// A size that it was never asked for is a person's, who has maximized it for
		// example, or the window manager's own. The window is open then, and an old
		// size that comes after that is one it has been restored to
		if (!t_is_believed)
		{
			forget();
			m_opening_until = m_placing_until = 0;
		}
	}
	else if (t_is_place)
		// What else it said before that comes at once, if it is not here yet
		m_asked_until = OXTMin(m_asked_until, p_now + WINDOW_SILENCE);
	else if (p_now < m_placing_until && p_has.x == 0 && p_has.y == 0)
	{
		doubt(p_now);
		return false;
	}

	m_rect = p_has;
	m_is_waiting = false;
	m_believed_at = 0;
	return true;
}

void OXTLinuxWindowRequests::doubt(real8 p_now)
{
	m_is_waiting = true;
	m_believed_at = p_now + WINDOW_SILENCE;
}

bool OXTLinuxWindowRequests::believe(const OXTRectangle& p_has, real8 p_now)
{
	const bool t_is_opening = p_now < m_opening_until;
	if (t_is_opening && !m_is_answered && !is_same_size(p_has, m_asked))
	{
		doubt(p_now);
		return false;
	}

	m_believed_at = 0;
	// While it opens it can still get an old size after it has had the right one
	if (t_is_opening && !m_is_old_full)
		m_is_believed = true;
	else
		forget();
	return true;
}

void OXTLinuxWindowRequests::remember(const OXTRectangle& p_rect)
{
	uindex_t i = 0;
	while (i < m_old_count && !OXTU_equal_rect(p_rect, m_old[i]))
		i++;
	if (i == kOldRects)
	{
		m_is_old_full = true;
		return;
	}
	m_old[i] = p_rect;
	if (i == m_old_count)
		m_old_count++;
}

void OXTLinuxWindowRequests::forget()
{
	m_old_count = 0;
	m_is_old_full = false;
}

bool OXTLinuxWindowRequests::is_old(const OXTRectangle& p_rect, bool p_size) const
{
	for (uindex_t i = 0; i < m_old_count; i++)
		if (p_size ? is_same_size(p_rect, m_old[i]) : is_same_place(p_rect, m_old[i]))
			return true;
	return m_is_old_full;
}

static void ask_window_manager(GdkWindow *p_window, const OXTRectangle& p_rect, bool p_move, bool p_resize)
{
	if (p_move && p_resize)
		gdk_window_move_resize(p_window, p_rect.x, p_rect.y, p_rect.width, p_rect.height);
	else if (p_move)
		gdk_window_move(p_window, p_rect.x, p_rect.y);
	else if (p_resize)
		gdk_window_resize(p_window, p_rect.width, p_rect.height);
}

// They are kept with the window
static OXTLinuxWindowRequests& window_requests(GdkWindow *p_window)
{
	static const char s_key[] = "oxt-window-requests";
	OXTLinuxWindowRequests *t_requests;
	t_requests = static_cast<OXTLinuxWindowRequests *>(g_object_get_data(G_OBJECT(p_window), s_key));
	if (t_requests == nullptr)
	{
		t_requests = new OXTLinuxWindowRequests;
		g_object_set_data_full(G_OBJECT(p_window), s_key, t_requests,
							   [](gpointer p_requests) { delete static_cast<OXTLinuxWindowRequests *>(p_requests); });
	}
	return *t_requests;
}

bool OXTLinuxWindowConfigured(GdkWindow *p_window, const OXTRectangle& p_said, OXTRectangle& r_rect)
{
	OXTScreenDC *t_screen = static_cast<OXTScreenDC *>(OXTscreen);
	if (!t_screen->device_getwindowgeometry(p_window, r_rect))
		return false;

	OXTLinuxWindowRequests& t_requests = window_requests(p_window);
	bool t_move, t_resize;
	if (t_requests.configured(p_said, r_rect, OXTscreen->clocktime(), t_move, t_resize))
		return true;
	ask_window_manager(p_window, t_requests.get_rect(), t_move, t_resize);
	t_screen->LookAtWindowsLater();
	return false;
}

// Of some windows the window manager has said only what was before the last request, and then
// nothing more: they have stayed there, and their stacks learn it now, as if it said so
// again. x_next becomes the time of the next look, when that is earlier
void OXTScreenDC::LookAtWindows(real8 p_now, real8& x_next)
{
	if (!m_looks_at_windows)
		return;
	m_looks_at_windows = false;

	for (uindex_t i = 0; i < OXTOpenStacksGetCount(); i++)
	{
		GdkWindow *t_window = OXTOpenStacksGet(i)->getwindow();
		if (t_window != nullptr)
			LookAtWindow(t_window, p_now, x_next);
	}
}

void OXTScreenDC::LookAtWindow(GdkWindow *p_window, real8 p_now, real8& x_next)
{
	OXTLinuxWindowRequests& t_requests = window_requests(p_window);
	if (t_requests.get_believed_at() == 0)
		return;
	const bool t_is_silent = p_now >= t_requests.get_believed_at();
	OXTRectangle t_rect;
	if (t_is_silent && !device_getwindowgeometry(p_window, t_rect))
		return;
	if (!t_is_silent || !t_requests.believe(t_rect, p_now))
	{
		m_looks_at_windows = true;
		x_next = OXTMin(x_next, t_requests.get_believed_at());
		return;
	}

	GdkEvent *t_event = gdk_event_new(GDK_CONFIGURE);
	t_event->configure.window = static_cast<GdkWindow *>(g_object_ref(p_window));
	t_event->configure.send_event = TRUE;
	t_event->configure.x = t_rect.x;
	t_event->configure.y = t_rect.y;
	t_event->configure.width = t_rect.width;
	t_event->configure.height = t_rect.height;
	EnqueueEvent(t_event);
}

// The rect that the window will have, if it does not have that already
static bool get_expected_rect(GdkWindow *p_window, OXTRectangle& r_rect)
{
	if (p_window == nullptr)
		return false;
	const OXTLinuxWindowRequests& t_requests = window_requests(p_window);
	if (!t_requests.is_waiting())
		return false;
	r_rect = t_requests.get_rect();
	return true;
}

////////////////////////////////////////////////////////////////////////////////

#ifdef _LINUX_GTK3
// While a user resizes a window of GDK 3, the window manager waits after each
// step until the window says that it is drawn in its new size. GDK says so when
// it draws. The engine draws its windows itself, and the display asks for no
// drawing where a window gets smaller. So nothing said it, and the window stood
// still: for a second with GNOME's window managers, half of one with Xfce's,
// until the button was let go with openbox, and for good with KDE's. A window
// without this property is not waited for, and GDK 2 gave it to none. GDK in
// turn waits for the word of a window manager that draws the screen, which has
// none for such a window: it must not, or it takes no more of what comes from
// the display.
static void tell_no_frames(GdkWindow *p_window)
{
	x11::gdk_x11_window_set_frame_sync_enabled(p_window, FALSE);
	gdk_property_delete(p_window, gdk_atom_intern_static_string("_NET_WM_SYNC_REQUEST_COUNTER"));
}
#endif

OXTStackWindow *OXTStackWindow::Create(OXTStack& p_stack)
{
	return new (nothrow) OXTLinuxStackWindow(p_stack);
}

void OXTLinuxStackWindow::Make(void)
{
	if (!OXTStartupHasUI())
		return;

	OXTScreenDC *screen = (OXTScreenDC *)OXTscreen;

	// IM-2013-10-08: [[ FullscreenMode ]] Don't change stack rect if fullscreen
	/* CODE DELETED */

	// OXT-Beyond: [[ HiDPI ]] The window's rect in logical coords, for
	// SetRect, and in screen coords, for the new window.
	OXTRectangle t_logical_rect;
	t_logical_rect = m_stack.view_getrect();

	if (t_logical_rect.width == 0)
		t_logical_rect.width = OXTminsize << 4;
	if (t_logical_rect.height == 0)
		t_logical_rect.height = OXTminsize << 3;

	OXTRectangle t_rect;
	// IM-2014-01-29: [[ HiDPI ]] Convert logical to screen coords
	t_rect = OXTscreen->logicaltoscreenrect(t_logical_rect);
	
        GdkWindowAttr gdkwa;
        guint gdk_valid_wa;
        gdk_valid_wa = GDK_WA_X|GDK_WA_Y|GDK_WA_VISUAL;
        gdkwa.x = t_rect.x;
        gdkwa.y = t_rect.y;
        gdkwa.width = t_rect.width;
        gdkwa.height = t_rect.height;
        gdkwa.wclass = GDK_INPUT_OUTPUT;
        gdkwa.window_type = GDK_WINDOW_TOPLEVEL;
        gdkwa.visual = screen->getvisual();
#ifndef _LINUX_GTK3
        gdkwa.colormap = screen->getcmap();
#endif
        gdkwa.event_mask = GDK_ALL_EVENTS_MASK & ~GDK_POINTER_MOTION_HINT_MASK;
        
        m_handle = gdk_window_new(screen->getroot(), &gdkwa, gdk_valid_wa);
        window_requests(m_handle).made(t_rect);
#ifdef _LINUX_GTK3
        tell_no_frames(m_handle);
#endif
        // OXT-Beyond: a new window is opaque, and applyupdates gives it the
        // stack's blendLevel when that differs (OXTStack::SetBlendLevel)
        SetBlendLevel(100);
        
        // OXT-Beyond: [[ HiDPI ]] Draw the window at the desktop's scale (as
        // on Windows, w32-window.cpp), before its shape is made at that scale.
        m_stack.view_setbackingscale(OXTLinuxGetLogicalToScreenScale());
        
        // FG-2014-07-30: [[ Bugfix 12905 ]]
        // This is necessary otherwise the window manager might ignore the
        // position that we have specified for the new window
        SetRect(t_logical_rect);
        
	// This is necessary to be able to receive drag-and-drop events
        gdk_window_register_dnd(m_handle);
        
	if (screen -> isbackdropshown())
            gdk_window_set_transient_for(m_handle, screen->get_backdrop());
        
	m_stack.loadwindowshape();
#ifndef _LINUX_GTK3
	// (No shape is sharp: OXTImage::makewindowshape makes none that is)
	if (HasSharpShape())
            gdk_window_shape_combine_mask(m_handle, (GdkPixmap*)GetShape()->handle, 0, 0);
#endif
        
        // At least one window has been created so startup is complete
        gdk_notify_startup_complete();
        
        // DEBUGGING
        //gdk_window_set_debug_updates(TRUE);
        //gdk_window_invalidate_rect(window, NULL, TRUE);
        //gdk_window_process_all_updates();

	gdk_display_sync(OXTLinuxGetDisplay());
}

void OXTLinuxStackWindow::SetOwner(void)
{
	if (m_stack.getrealmode() == WM_MODAL || m_stack.getrealmode() == WM_SHEET)
	{
		Window t_window = nullptr;
		if (m_stack.getrealmode() == WM_SHEET)
		{
			t_window = m_stack.getparentwindow();
		}
		
		if (nullptr == t_window && OXTTopStackGet() != nil) 
		{
			t_window = OXTTopStackGet()->getwindow();
		}
		gdk_window_set_transient_for(m_handle, t_window);

		// OXT-Beyond: without the mark where GNOME would move the IDE's docked
		// menu bar along with the dialog (lnxmisc.cpp)
		extern bool OXTLinuxDialogWouldDragOwner(GdkWindow *p_owner);
		gdk_window_set_modal_hint(m_handle, OXTLinuxDialogWouldDragOwner(t_window) ? FALSE : TRUE);
	}
}

// IM-2013-10-08: [[ FullscreenMode ]] Separate out window sizing hints
void OXTLinuxStackWindow::UpdateSizeLimits(void)
{
	if (!m_stack.getopened() || !OXTStartupHasUI() || m_handle == DNULL)
		return;

	if (m_stack.getopened())
	{
		// IM-2013-08-12: [[ ResIndependence ]] Use device coordinates when setting WM hints
		GdkGeometry t_geo;
        gint t_flags = 0;
		if (m_stack.getflag(F_RESIZABLE))
		{
			// IM-2013-10-18: [[ FullscreenMode ]] Assume min/max sizes in view coords
			// for resizable stacks - transform to device coords
			OXTRectangle t_minrect, t_maxrect;
			t_minrect = OXTRectangleMake(0, 0, m_stack.getminwidth(), m_stack.getminheight());
			t_maxrect = OXTRectangleMake(0, 0, m_stack.getmaxwidth(), m_stack.getmaxheight());
			
			// IM-2014-01-29: [[ HiDPI ]] Convert logical to screen coords
			t_minrect = OXTscreen->logicaltoscreenrect(t_minrect);
			t_maxrect = OXTscreen->logicaltoscreenrect(t_maxrect);
			
            t_geo.min_width = t_minrect.width;
            t_geo.max_width = t_maxrect.width;
            t_geo.min_height = t_minrect.height;
            t_geo.max_height = t_maxrect.height;
            t_flags |= GDK_HINT_MIN_SIZE|GDK_HINT_MAX_SIZE;
		}
		else
		{
			// IM-2014-01-29: [[ HiDPI ]] Convert logical to screen coords
			OXTRectangle t_device_rect;
			t_device_rect = OXTscreen->logicaltoscreenrect(m_stack.view_getrect());
			
			t_geo.min_width = t_geo.max_width = t_device_rect.width;
            t_geo.min_height = t_geo.max_height = t_device_rect.height;
            t_flags |= GDK_HINT_MIN_SIZE|GDK_HINT_MAX_SIZE;
		}
		
        t_geo.win_gravity = GDK_GRAVITY_STATIC;
        t_flags |= GDK_HINT_WIN_GRAVITY;
        
        gdk_window_set_geometry_hints(m_handle, &t_geo, GdkWindowHints(t_flags));
	}
}

// What the window manager is told that a stack's window is, and what it is asked to put
// around it
OXTLinuxWindowStyle OXTLinuxGetWindowStyle(const OXTWindowTraits& p_traits)
{
	OXTLinuxWindowStyle t_style;

	// Choose the appropriate type hint for the window
	switch (p_traits.mode)
	{
	case WM_PALETTE:
		t_style.type = GDK_WINDOW_TYPE_HINT_UTILITY;
		break;
	case WM_MODAL:
	case WM_SHEET:
	case WM_DRAWER:
		t_style.type = GDK_WINDOW_TYPE_HINT_DIALOG;
		break;
	case WM_PULLDOWN:
		t_style.type = GDK_WINDOW_TYPE_HINT_DROPDOWN_MENU;
		break;
	case WM_POPUP:
	case WM_OPTION:
	case WM_CASCADE:
		t_style.type = GDK_WINDOW_TYPE_HINT_POPUP_MENU;
		break;
	case WM_COMBO:
		t_style.type = GDK_WINDOW_TYPE_HINT_COMBO;
		break;
	case WM_TOOLTIP:
		t_style.type = GDK_WINDOW_TYPE_HINT_TOOLTIP;
		break;
	default:
		t_style.type = GDK_WINDOW_TYPE_HINT_NORMAL;
		break;
	}

	t_style.is_unmanaged = p_traits.mode >= WM_PULLDOWN && p_traits.mode <= WM_LICENSE;

	// What decorations and modifications should the window have?
	if (p_traits.has_decorations)
	{
		t_style.decorations = 0;
		t_style.functions = 0;

		if ((p_traits.decorations & (WD_TITLE | WD_MENU | WD_MINIMIZE | WD_MAXIMIZE | WD_CLOSE)) != 0 && p_traits.is_resizable)
		{
			t_style.decorations |= GDK_DECOR_RESIZEH;
			t_style.functions |= GDK_FUNC_RESIZE;
		}
		if (p_traits.decorations & WD_TITLE)
			t_style.decorations |= GDK_DECOR_TITLE | GDK_DECOR_BORDER;
		if (p_traits.decorations & WD_MENU)
			t_style.decorations |= GDK_DECOR_MENU;
		if (p_traits.decorations & WD_MINIMIZE)
		{
			t_style.decorations |= GDK_DECOR_MINIMIZE;
			t_style.functions |= GDK_FUNC_MINIMIZE;
		}
		if (p_traits.decorations & WD_MAXIMIZE)
		{
			t_style.decorations |= GDK_DECOR_MAXIMIZE;
			t_style.functions |= GDK_FUNC_MAXIMIZE;
		}
		//TS-2007-08-20 Added handler for WD_CLOSE
		if (p_traits.decorations & WD_CLOSE)
			t_style.functions |= GDK_FUNC_CLOSE;
		if (p_traits.decorations != 0)
			t_style.functions |= GDK_FUNC_MOVE;

		if (p_traits.decorations & WD_SHAPE)
			t_style.decorations = 0;

		return t_style;
	}

	if (p_traits.is_resizable)
	{
		t_style.decorations = GDK_DECOR_RESIZEH | GDK_DECOR_MAXIMIZE | GDK_DECOR_TITLE;
		t_style.functions = GDK_FUNC_RESIZE | GDK_FUNC_MOVE | GDK_FUNC_MAXIMIZE | GDK_FUNC_CLOSE;
	}
	else
	{
		t_style.decorations = GDK_DECOR_TITLE | GDK_DECOR_BORDER;
		t_style.functions = GDK_FUNC_MOVE | GDK_FUNC_MINIMIZE | GDK_FUNC_CLOSE;
	}

	switch (p_traits.mode)
	{
	case WM_PALETTE:
		// A palette asks for its border too. A resizable one asked for
		// its title but not its border, and labwc (the Raspberry Pi OS
		// desktop) frames a utility window only when it asks for its
		// border: the Property Inspector had no title bar there and
		// could not be moved or closed (LittleNemo, forum p27847, on
		// OXTB7, whose engine has the same code). A palette that cannot
		// be resized already asked for it; other windows are as they
		// were (tools/ci/palette_border_check.py)
		t_style.decorations |= GDK_DECOR_MENU | GDK_DECOR_BORDER;
		break;
	case WM_TOP_LEVEL:
	case WM_TOP_LEVEL_LOCKED:
	case WM_MODELESS:
	case WM_DRAWER:
		t_style.decorations |= GDK_DECOR_MENU;
		if (p_traits.width > DECORATION_MINIMIZE_WIDTH)
		{
			t_style.decorations |= GDK_DECOR_MINIMIZE;
			t_style.functions |= GDK_FUNC_MINIMIZE;
		}
		break;
	case WM_LICENSE:
		t_style.functions = 0;
		break;
	default:
		break;
	}

	return t_style;
}

// The name of the program that a window belongs to, by which a desktop knows its icon and
// puts its windows together
static void set_window_class(GdkWindow *p_window)
{
    // GDK does not provide an easy way to change the WM class properties after
    // window creation time. As a result, we have to do it manually.
    x11::XClassHint chints;

	// Use the name of the home stack as the application name for standalones
	// and the LiveCode name and version for the IDE
    OXTAutoStringRef t_app_name;
    OXTAutoStringRefAsCString t_app_name_cstr;
	int t_env = OXTModeGetEnvironmentType();
	if (t_env == kOXTModeEnvironmentTypeEditor
		|| t_env == kOXTModeEnvironmentTypeInstaller
		|| t_env == kOXTModeEnvironmentTypeServer)
	{
        
        OXTAutoStringRef t_edition_name;
        if (OXTStringCreateMutable(0, &t_app_name) &&
            OXTEditionStringFromLicenseClass(OXTlicenseparameters.license_class, &t_edition_name))
		{
			bool t_success = true;
			if (t_env == kOXTModeEnvironmentTypeEditor)
				t_success = OXTStringAppendFormat(*t_app_name, "%s%@_%s", OXTapplicationstring, *t_edition_name, OXT_BUILD_ENGINE_SHORT_VERSION);
			else
				t_success = OXTStringAppendFormat(*t_app_name, "%s%@_%@_%s", OXTapplicationstring, *t_edition_name, OXTModeGetEnvironment(), OXT_BUILD_ENGINE_SHORT_VERSION);
				
			if (t_success)
			{
				t_success = OXTStringFindAndReplaceChar(*t_app_name, '.', '_', kOXTStringOptionCompareExact) 
					&& OXTStringFindAndReplaceChar(*t_app_name, '-', '_', kOXTStringOptionCompareExact);
			}

			// OXT-Beyond: a launcher's suffix for the IDE's class
			// (OXTLinuxAppendWindowClassSuffix in lnxmisc.cpp)
			if (t_success && t_env == kOXTModeEnvironmentTypeEditor)
			{
				extern bool OXTLinuxAppendWindowClassSuffix(OXTStringRef x_class);
				t_success = OXTLinuxAppendWindowClassSuffix(*t_app_name);
			}
			
			if (!t_success)
				t_app_name.Reset();
		}
	}
	else
	{
		t_app_name = OXTNameGetString(OXTdispatcher->gethome()->getname());
	}

    if (t_app_name_cstr.Lock(*t_app_name))
	{
		chints.res_name = (char*)*t_app_name_cstr;
		chints.res_class = (char*)*t_app_name_cstr;
    	x11::XSetClassHint(x11::gdk_x11_display_get_xdisplay(OXTLinuxGetDisplay()), x11::gdk_x11_drawable_get_xid(p_window), &chints);
	}
}

void OXTLinuxStackWindow::UpdateStyle(void)
{
	if (!m_stack.getopened() || !OXTStartupHasUI() || m_handle == DNULL)
		return;
		
	OXTLinuxWindowStyle t_style;
	t_style = OXTLinuxGetWindowStyle(GetTraits());

	gdk_window_set_type_hint(m_handle, t_style.type);
	gdk_window_set_override_redirect(m_handle, t_style.is_unmanaged);

    // TODO: initial input focus
	//whints.input = OXTpointerfocus;
	// (The initial state, for startUpIconic, is set in DoOpen.)

    gdk_window_set_group(m_handle, ((OXTScreenDC*)OXTscreen)->GetNullWindow());
    
	set_window_class(m_handle);

    // TODO: is this just another way of ensuring on-top-ness?
	//if (mode >= WM_PALETTE)
	//{
	//	uint4 data = 5;
	//	XChangeProperty(OXTLinuxGetDisplay(), window, OXTlayeratom, XA_CARDINAL, 32,
	//	                PropModeReplace, (unsigned char *)&data, 1);
	//}
	
	// (According to the GDK documentation, most WMs ignore the Motif hints anyway)
	gdk_window_set_decorations(m_handle, GdkWMDecoration(t_style.decorations));
	gdk_window_set_functions(m_handle, GdkWMFunction(t_style.functions));

	//TS 2007-11-08 : Adding in additional hint _NET_WM_STATE == _NET_WM_STATE_ABOVE if we have set WD_UTILITY (i.e. systemwindow == true)
	if (m_stack.getdecorations() & WD_UTILITY)
	{
		gdk_window_set_keep_above(m_handle, TRUE);
	}
	
	extern void OXTLinuxWindowPutOnBackdrop(Window_mode p_mode, GdkWindow *p_window);
	OXTLinuxWindowPutOnBackdrop(m_stack.getrealmode(), m_handle);

	OXTOpenStacksRaisePalettes(&m_stack);

	// OXT-Beyond: a palette that opens belongs to the stack in front, where
	// the window manager needs telling (labwc, KDE's; see OXTLinuxSetPaletteOwner)
	if (m_stack.getrealmode() == WM_PALETTE && OXTTopStackGet() != nil)
	{
		extern void OXTLinuxSetPaletteOwner(OXTStack *p_palette, OXTStack *p_owner);
		OXTLinuxSetPaletteOwner(&m_stack, OXTTopStackGet());
	}
}

void OXTLinuxStackWindow::FreeShapeHandle(OXTWindowShape& x_shape)
{
	// If the mask is sharp, then 'handle' is a Pixmap used to set the window
	// shape. Otherwise it is nil.
	if (x_shape . is_sharp && x_shape . handle != nil)
	{
		GdkPixmap *t_pixmap;
		t_pixmap = (GdkPixmap*)x_shape . handle;
		((OXTScreenDC*)OXTscreen) -> freepixmap(t_pixmap);
	}
}

OXTRectangle OXTLinuxStackWindow::GetContentRect(void) const
{
	// OXT-Beyond: the rect it will have, if the window manager has not come yet to
	// what it was asked for. A stack that a script closed, moved and opened at
	// once had its old rect back in its openStack handler
	OXTRectangle t_rect;
	if (!get_expected_rect(m_handle, t_rect))
		static_cast<OXTScreenDC *>(OXTscreen)->device_getwindowgeometry(m_handle, t_rect);
	return OXTscreen->screentologicalrect(t_rect);
}

void OXTLinuxStackWindow::GetFrame(OXTRectangle& r_content, OXTRectangle& r_frame) const
{
	OXTScreenDC *t_screen;
	t_screen = static_cast<OXTScreenDC *>(OXTscreen);

	// The window manager can move the window between the two questions: then they are asked
	// again
	OXTRectangle t_content;
	GdkRectangle t_frame;
	t_screen->device_getwindowgeometry(m_handle, t_content);
	for (int i = 0; i < 3; i++)
	{
		OXTRectangle t_before;
		t_before = t_content;
		gdk_window_get_frame_extents(m_handle, &t_frame);
		t_screen->device_getwindowgeometry(m_handle, t_content);
		if (OXTU_equal_rect(t_before, t_content))
			break;
	}

	r_content = t_screen->screentologicalrect(t_content);
	r_frame = t_screen->screentologicalrect(OXTRectangleMake(t_frame.x, t_frame.y, t_frame.width, t_frame.height));
}

// IM-2014-01-29: [[ HiDPI ]] Placeholder method for Linux HiDPI support
// OXT-Beyond: [[ HiDPI ]] Where the desktop scales, set the geometry (and the
// size limits) in screen coords.
void OXTLinuxStackWindow::SetRect(const OXTRectangle &p_rect)
{
	OXTGFloat t_scale;
	t_scale = OXTLinuxGetLogicalToScreenScale();
	if (t_scale == 1.0)
	{
		SetRectOnScreen(p_rect, m_stack.getminwidth(), m_stack.getminheight(), m_stack.getmaxwidth(), m_stack.getmaxheight());
		return;
	}

	OXTRectangle t_minrect, t_maxrect;
	t_minrect = OXTscreen->logicaltoscreenrect(OXTRectangleMake(0, 0, m_stack.getminwidth(), m_stack.getminheight()));
	t_maxrect = OXTscreen->logicaltoscreenrect(OXTRectangleMake(0, 0, m_stack.getmaxwidth(), m_stack.getmaxheight()));
	SetRectOnScreen(OXTscreen->logicaltoscreenrect(p_rect),
						t_minrect.width, t_minrect.height,
						t_maxrect.width, t_maxrect.height);
}

// IM-2013-08-12: [[ ResIndependence ]] factor out device-specific window-sizing code
// set window rect to p_rect
// IM-2014-01-29: [[ HiDPI ]] Parameterize min/max width/height
void OXTLinuxStackWindow::SetRectOnScreen(const OXTRectangle &p_rect,
	uint32_t p_minwidth, uint32_t p_minheight,
	uint32_t p_maxwidth, uint32_t p_maxheight)
{
	// Get the position of the window in root coordinates
    gint t_root_x, t_root_y;
    gdk_window_get_origin(m_handle, &t_root_x, &t_root_y);
    
    // Get the dimensions of the window
    gint t_width, t_height;
    t_width = gdk_window_get_width(m_handle);
    t_height = gdk_window_get_height(m_handle);
    
    OXTRectangle t_old_rect;
    t_old_rect = OXTU_make_rect(t_root_x, t_root_y, t_width, t_height);
    
    // Where it is, is for the window manager to say, if the stack is told to leave that to it
    // and has not been moved since
    bool t_place;
    t_place = !m_stack.getflag(F_WM_PLACE) || m_stack.getstate(CS_BEEN_MOVED);
    if (t_place)
    {
        GdkGeometry t_geom;
        t_geom.win_gravity = GDK_GRAVITY_STATIC;
        
        gint t_hints = GDK_HINT_MIN_SIZE|GDK_HINT_MAX_SIZE|GDK_HINT_WIN_GRAVITY;
        
        if (m_stack.getflag(F_RESIZABLE))
        {
            t_geom.min_width = p_minwidth;
            t_geom.max_width = p_maxwidth;
            t_geom.min_height = p_minheight;
            t_geom.max_height = p_maxheight;
        }
        else
        {
            t_geom.min_width = t_geom.max_width = p_rect.width;
            t_geom.min_height = t_geom.max_height = p_rect.height;
        }
        
        // By setting these "user" flags, we tell the window manager that we
        // know best and it should not attempt to remove or resize the window
        // according to its preferences.
        t_hints |= GDK_HINT_USER_POS | GDK_HINT_USER_SIZE;
        
        gdk_window_set_geometry_hints(m_handle, &t_geom, GdkWindowHints(t_hints));
    }
    
    bool t_move, t_resize;
    window_requests(m_handle).ask(p_rect, t_old_rect, t_place, OXTscreen->clocktime(), t_move, t_resize);

    ask_window_manager(m_handle, p_rect, t_move, t_resize);

    // Set the fullscreen-ness of the window appropriately
    // Use the window manager to set to full screen.
    if (m_stack.getextendedstate(ECS_FULLSCREEN))
        gdk_window_fullscreen(m_handle);
    else
        gdk_window_unfullscreen(m_handle);
}

void OXTLinuxStackWindow::DoOpen(bool p_override)
{
	// MW-2010-11-29: Make sure we reset the geometry on the window before
	//   it gets mapped - otherwise we will get upward drift due to StaticGravity
	//   being used.
	m_stack.setgeom();
	// startUpIconic: open the window minimised. For a window that isn't
	// mapped yet, GDK makes this its initial state when it is shown.
	if (m_stack.getflag(F_START_UP_ICONIC) && !gdk_window_is_visible(m_handle))
		DoIconify();
	// OXT-Beyond: a window that was on the screen before is asked for its
	// rect again, also when nothing has changed: the window manager moves it
	// as it takes it out of its frame (OXTLinuxWindowRequests)
	if (!gdk_window_is_visible(m_handle))
	{
		OXTLinuxWindowRequests& t_requests = window_requests(m_handle);
		if (t_requests.returns_to_screen())
			SetRect(m_stack.view_getrect());
		t_requests.opens(OXTscreen->clocktime());
		static_cast<OXTScreenDC *>(OXTscreen)->LookAtWindowsLater();
	}

	// OXT-Beyond: (see there. The window manager has no part in a menu)
	extern void OXTLinuxWindowOpensAgain(GdkWindow *p_window);
	if (!p_override && !gdk_window_is_visible(m_handle))
		OXTLinuxWindowOpensAgain(m_handle);

	gdk_window_show(m_handle);
	OXTOpenStacksEnableForModal(m_handle, false);
	SetOwner();
}

void OXTLinuxStackWindow::DoClose(void)
{
	OXTOpenStacksEnableForModal(m_handle, true);
	extern void OXTLinuxWindowClose(GdkWindow *p_window);
	OXTLinuxWindowClose(m_handle);
}

void OXTLinuxStackWindow::DoRaise(void)
{
	gdk_window_raise(m_handle);
}

void OXTLinuxStackWindow::DoIconify(void)
{
	gdk_window_iconify(m_handle);
}

void OXTLinuxStackWindow::DoUniconify(void)
{
	gdk_window_deiconify(m_handle);
}

void OXTLinuxStackWindow::DoSetTitle(OXTStringRef p_title)
{
	OXTAutoStringRefAsUTF8String t_title;
	if (!t_title . Lock(p_title))
	{
		OXTNoMemoryTellScript();
		return;
	}

	gdk_window_set_title(m_handle, *t_title);
}

void OXTLinuxStackWindow::DoSetCursor(OXTCursorRef p_cursor)
{
	if (p_cursor == nil)
		p_cursor = OXTCursorsGetStandard(PI_NONE);

	if (p_cursor != nil)
	{
		if (p_cursor -> handle != nil)
			gdk_window_set_cursor(m_handle, p_cursor->handle);

		gdk_display_flush(static_cast<OXTScreenDC *>(OXTscreen)->getDisplay());
	}
}

void OXTLinuxStackWindow::DoTakeKeyboard(void)
{
	gdk_window_focus(m_handle, OXTInputGetEventTime());
}

void OXTLinuxStackWindow::DoDestroy(void)
{
	static_cast<OXTScreenDC *>(OXTscreen)->IME_LeaveWindow(m_handle);
	gdk_window_destroy(m_handle);
}

void OXTLinuxStackWindow::SetOpacity(uint8_t p_level)
{
	gdouble t_opacity;
	t_opacity = gdouble(p_level) / 255.0;

    if (p_level == 255)
        gdk_window_set_opacity(m_handle, 1.0);
    else
        gdk_window_set_opacity(m_handle, t_opacity);
}

void OXTLinuxStackWindow::SetEnabled(bool p_enable)
{
	gint t_event_mask;
    
    if (p_enable)
    {
        t_event_mask = GDK_ALL_EVENTS_MASK & ~GDK_POINTER_MOTION_HINT_MASK;
    }
    else
    {
        t_event_mask = GDK_EXPOSURE_MASK | GDK_STRUCTURE_MASK | GDK_PROPERTY_CHANGE_MASK;
    }
    
	gdk_window_set_events(m_handle, GdkEventMask(t_event_mask));
}

////////////////////////////////////////////////////////////////////////////////

bool OXTScreenDC::device_getwindowgeometry(Window w, OXTRectangle &drect)
{
	gint x, y;
	gint width, height;
    
#ifdef _LINUX_GTK3
    gdk_window_get_geometry(w, NULL, NULL, &width, &height);
#else
    gdk_window_get_geometry(w, NULL, NULL, &width, &height, NULL);
#endif
    gdk_window_get_origin(w, &x, &y);
    
	OXTU_set_rect(drect, x, y, width, height);
	return true;
}

uintptr_t OXTScreenDC::dtouint(Drawable d)
{
    if (d == DNULL)
        return 0;
    
    // OXT-Beyond: A window inside another one has no XID until somebody asks for it: GDK
    // makes an X window of it then. The windows of the desktop's dialogs come here with
    // their events (OXTDispatch::findstackd), and with GTK 3 the rows in the list of places
    // of its file dialogs were drawn on top of themselves from then on. No stack has such
    // a window.
    if (gdk_window_get_window_type(d) == GDK_WINDOW_CHILD)
        return 0;
    
	// Return the XID
    return x11::gdk_x11_drawable_get_xid(d);
}

Boolean OXTScreenDC::uinttowindow(uintptr_t id, Window &w)
{
    // Look up the XID in GDK's window table
    w = x11::gdk_x11_window_lookup_for_display(dpy, id);
	return True;
}

// How much room the title bar of a window needs, for what brings one back to the screen
#define WM_TITLE_HEIGHT 16

// IM-2014-01-29: [[ HiDPI ]] Placeholder method for Linux HiDPI support
// OXT-Beyond: [[ HiDPI ]] Where the desktop scales, bound the rect in device
// coords and give it back in logical ones.
void OXTScreenDC::platform_boundrect(OXTRectangle &rect, Boolean title, Window_mode m, Boolean resizable)
{
	if (OXTLinuxGetLogicalToScreenScale() == 1.0)
	{
		device_boundrect(rect, title, m);
		return;
	}

	OXTRectangle t_rect;
	t_rect = logicaltoscreenrect(rect);
	device_boundrect(t_rect, title, m);

	// Only the position moves: keep the size as it was given.
	OXTPoint t_origin;
	t_origin = screentologicalpoint(OXTPointMake(t_rect.x, t_rect.y));
	rect.x = t_origin.x;
	rect.y = t_origin.y;
}

void OXTScreenDC::device_boundrect(OXTRectangle &rect, Boolean title, Window_mode m)
{
	OXTRectangle srect;
	if (m >= WM_MODAL)
	{
		// (On the screen that most of it is on, not across two, as on Windows and the Mac)
		OXTDisplay t_display;
		if (getnearestdisplay(screentologicalrect(rect), t_display))
			srect = logicaltoscreenrect(t_display . viewport);
		else
			OXTU_set_rect(srect, 0, 0, device_getwidth(), device_getheight());
	}
	else
	{
		// IM-2014-01-29: [[ HiDPI ]] Convert logical to screen coords
		srect = logicaltoscreenrect(OXTInterfaceWindowSettings() . bounding_rect);
	}
	
	
	if (rect.x < srect.x)
		rect.x = srect.x;
	else
		if (rect.x + rect.width > srect.x + srect.width)
			rect.x = srect.x + srect.width - rect.width;
	int2 top = title ? WM_TITLE_HEIGHT : 0;
	srect.y += top;
	srect.height -= top;
	if (rect.y < srect.y)
		rect.y = srect.y;
	else
		if (rect.y + rect.height > srect.y + srect.height)
			rect.y = srect.y + srect.height - rect.height;
}
