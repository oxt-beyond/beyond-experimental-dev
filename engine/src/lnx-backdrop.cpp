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

// The backdrop on Linux: the colour or the picture behind all stacks

#include "lnxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "card.h"
#include "globals.h"
#include "graphics_util.h"
#include "interface-settings.h"
#include "stack.h"
#include "stack-window.h"
#include "currentstacks.h"
#include "stacklst.h"
#include "uidc.h"

#include "lnxdc.h"

#ifdef _LINUX_GTK3
namespace x11
{
#include <cairo-xlib.h>
}
#endif

////////////////////////////////////////////////////////////////////////////////

// Another program comes to the front, or this one does again
void OXTScreenDC::hidebackdrop(bool p_hide)
{
	if (!backdrop_active || p_hide == m_backdrop_away)
		return;

	if (p_hide && !OXTInterfaceWindowSettings() . hide_backdrop)
		return;

	m_backdrop_away = p_hide;
	if (p_hide)
		gdk_window_hide(backdrop);
	else
		showbackdrop();
	OXTOpenStacksPutOnBackdrop();
}


void OXTScreenDC::createbackdrop_window(void)
{
	GdkWindowAttr gdkwa;
    gdkwa.event_mask = GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_FOCUS_CHANGE_MASK
        | GDK_POINTER_MOTION_MASK | GDK_ENTER_NOTIFY_MASK | GDK_LEAVE_NOTIFY_MASK | GDK_EXPOSURE_MASK;
    gdkwa.x = gdkwa.y = 0;
    gdkwa.width = gdkwa.height = 100;
    gdkwa.wclass = GDK_INPUT_OUTPUT;
    gdkwa.visual = getvisual();
#ifndef _LINUX_GTK3
    gdkwa.colormap = getcmap();
#endif
    gdkwa.window_type = GDK_WINDOW_TOPLEVEL;
    
    backdrop = gdk_window_new(getroot(), &gdkwa, GDK_WA_VISUAL);
    gdk_display_sync(OXTLinuxGetDisplay());
}


void OXTScreenDC::enablebackdrop(void)
{
	if (backdrop_active)
		return;
	
	if (backdrop != DNULL)
	{
		backdrop_active = true;
		m_backdrop_away = false;
		showbackdrop();
	}
    // MDW [17323] - refresh *after* the gdk calls
    OXTOpenStacksPutOnBackdrop();
	raisestacks(DNULL);
}

// Its window has no frame, covers all screens and comes below the stacks
void OXTScreenDC::showbackdrop(void)
{
	gdk_window_set_functions(backdrop, GdkWMFunction(0));
	gdk_window_set_decorations(backdrop, GdkWMDecoration(0));
	gdk_window_set_skip_taskbar_hint(backdrop, TRUE);
	gdk_window_set_skip_pager_hint(backdrop, TRUE);
	placebackdrop();
	gdk_window_lower(backdrop);
	gdk_window_show_unraised(backdrop);
}

// OXT-Beyond: is the stack's window one the keyboard can be given to: open,
// shown, not iconified and mapped on the screen, in a mode a window takes the
// keys in (not a menu, a popup or a tooltip).
static bool backdrop_focus_candidate(OXTStack *p_stack, bool p_modal)
{
    if (p_stack == nil || !p_stack->getopened() || p_stack->isiconic() || !p_stack->isvisible(false))
        return false;

    Window_mode t_mode = p_stack->getmode();
    if (p_modal ? (t_mode != WM_MODAL && t_mode != WM_SHEET) : (t_mode < WM_TOP_LEVEL || t_mode > WM_SHEET))
        return false;

    Window t_window = p_stack->getwindow();
    return t_window != nil && gdk_window_is_viewable(t_window);
}

// The window manager puts a new window on top of all others, and what is transient for it above
// it. But Openbox looks for the latter only when it raises a window, so the backdrop is in front
// of the stacks where a panel keeps an edge of the screen free (without one it takes a window as
// large as the screen for one that is full screen). p_active is the one that comes last, if any
void OXTScreenDC::raisestacks(Window p_active)
{
	if (!isbackdropshown() || !m_application_has_focus || OXTOpenStacksGetCount() == 0)
		return;

	for (uindex_t i = OXTOpenStacksGetCount(); i > 0; i--)
	{
		OXTStack *t_stack = OXTOpenStacksGet(i - 1);
		if (backdrop_focus_candidate(t_stack, false))
			t_stack -> getstackwindow() . Raise();
	}

	if (p_active != DNULL)
		gdk_window_raise(p_active);
}

void OXTScreenDC::placebackdrop(void)
{
	if (backdrop != DNULL)
		gdk_window_move_resize(backdrop, 0, 0, device_getwidth(), device_getheight());
}

void OXTScreenDC::disablebackdrop(void)
{
	if (!backdrop_active)
		return;

	backdrop_active = false;

	if (backdrop != DNULL)
		gdk_window_hide(backdrop);
	OXTOpenStacksPutOnBackdrop();
}

#ifdef _LINUX_GTK3
// The pixel of an opaque colour on a TrueColor visual. On one with alpha, the
// bits that no colour uses are the alpha's, and are set, as GDK 2 set them
static unsigned long OXTLinuxGetPixel(GdkVisual *p_visual, const OXTColor& p_colour)
{
    guint32 t_mask;
    gint t_shift, t_bits;
    unsigned long t_pixel, t_used;
    gdk_visual_get_red_pixel_details(p_visual, &t_mask, &t_shift, &t_bits);
    t_pixel = (unsigned long)(p_colour.red >> (16 - t_bits)) << t_shift;
    t_used = t_mask;
    gdk_visual_get_green_pixel_details(p_visual, &t_mask, &t_shift, &t_bits);
    t_pixel |= (unsigned long)(p_colour.green >> (16 - t_bits)) << t_shift;
    t_used |= t_mask;
    gdk_visual_get_blue_pixel_details(p_visual, &t_mask, &t_shift, &t_bits);
    t_pixel |= (unsigned long)(p_colour.blue >> (16 - t_bits)) << t_shift;
    t_used |= t_mask;
    if (gdk_visual_get_depth(p_visual) == 32)
        t_pixel |= 0xffffffffUL & ~t_used;
    return t_pixel;
}
#endif

bool OXTPatternToX11Pixmap(OXTPatternRef p_pattern, Pixmap &r_pixmap);
void OXTScreenDC::configurebackdrop(const OXTColor& p_colour, OXTPatternRef p_pattern)
{
	// IM-2014-04-15: [[ Bug 11603 ]] Convert pattern to Pixmap for use with XSetWindowAttributes structure
	freepixmap(m_backdrop_pixmap);
    m_backdrop_pixmap = NULL;
	
	// (without a pixmap it has the colour)
	if (p_pattern != nil && !OXTPatternToX11Pixmap(p_pattern, m_backdrop_pixmap))
		m_backdrop_pixmap = NULL;
		
	if ( backdrop == DNULL ) 
		createbackdrop_window();
	
    if (m_backdrop_pixmap == nil)
    {
        backdropcolor = p_colour;
    }
	else
		OXTColorSetPixel(backdropcolor, 0);
	
    if (backdrop == DNULL)
        return;
    
#ifdef _LINUX_GTK3
	// GDK 3 leaves a window's background to whoever draws the window. The X
	// server paints this one, as it does with GDK 2.
	x11::Display *t_xdisplay;
	t_xdisplay = x11::gdk_x11_display_get_xdisplay(dpy);
	x11::Window t_xwindow;
	t_xwindow = x11::gdk_x11_window_get_xid(backdrop);
	if (m_backdrop_pixmap != nullptr)
	{
		cairo_surface_flush(m_backdrop_pixmap);
		x11::XSetWindowBackgroundPixmap(t_xdisplay, t_xwindow, x11::cairo_xlib_surface_get_drawable(m_backdrop_pixmap));
	}
	else
		x11::XSetWindowBackground(t_xdisplay, t_xwindow, OXTLinuxGetPixel(gdk_window_get_visual(backdrop), p_colour));
	x11::XClearWindow(t_xdisplay, t_xwindow);
#else
	if (m_backdrop_pixmap != DNULL)
	{
		gdk_window_set_back_pixmap(backdrop, m_backdrop_pixmap, FALSE);
	}
	else
	{
		GdkColor t_colour;
        t_colour.red = p_colour.red;
        t_colour.green = p_colour.green;
        t_colour.blue = p_colour.blue;
        gdk_rgb_find_color(gdk_drawable_get_colormap(backdrop), &t_colour);
        gdk_window_set_background(backdrop, &t_colour);
	}
    
    gdk_window_clear(backdrop);
#endif

	OXTOpenStacksPutOnBackdrop();
}


void OXTScreenDC::assignbackdrop(Window_mode p_mode, Window p_window)
{
	extern bool OXTLinuxPaletteStaysWithOwner(Window p_window);
	if (p_mode == WM_PALETTE && OXTLinuxPaletteStaysWithOwner(p_window))
		return;

	if (p_mode <= WM_PALETTE && backdrop != DNULL)
    {
        if (isbackdropshown())
            gdk_window_set_transient_for(p_window, backdrop);
        else
            gdk_property_delete(p_window, gdk_atom_intern_static_string("WM_TRANSIENT_FOR"));
    }
}


void OXTScreenDC::destroybackdrop()
{
	if (backdrop != DNULL)
	{
		gdk_window_hide(backdrop);
        gdk_window_destroy(backdrop);
		backdrop = DNULL;
	}
	
	freepixmap(m_backdrop_pixmap);
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: the window of ours the keyboard belongs in when the window
// manager has put it in the backdrop. While the backdrop is shown every
// stack's window is transient for it (assignbackdrop), and a window manager
// that loses the window with the focus gives the focus to the window that one
// was transient for: Mutter does, under Wayland (XWayland) at least, when a
// palette closes (the IDE's Ctrl+M closes the Message Box, Ctrl+T the Tools
// palette). The backdrop is no stack, so the keys went nowhere, and as it
// skips the taskbar the dock showed no application active, until a click.
// A modal dialog first, then the topStack, then the frontmost other stack on
// the screen, one that is not a palette before a palette; nil when no stack
// is on the screen (the keys then stay in the backdrop, as before).
Window OXTLinuxGetFocusOfBackdrop(void)
{
    for (uindex_t i = 0; i < OXTOpenStacksGetCount(); i++)
        if (backdrop_focus_candidate(OXTOpenStacksGet(i), true))
            return OXTOpenStacksGet(i)->getwindow();

    if (OXTTopStackGet() != nil && backdrop_focus_candidate(OXTTopStackGet(), false))
        return OXTTopStackGet()->getwindow();

    Window t_palette = nil;
    for (uindex_t i = 0; i < OXTOpenStacksGetCount(); i++)
    {
        OXTStack *t_stack = OXTOpenStacksGet(i);
        if (backdrop_focus_candidate(t_stack, false))
        {
            if (t_stack->getmode() != WM_PALETTE)
                return t_stack->getwindow();
            if (t_palette == nil)
                t_palette = t_stack->getwindow();
        }
    }

    return t_palette;
}
