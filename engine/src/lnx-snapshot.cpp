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

// The pictures that scripts take of the screen on Linux, and the area of it that a user
// draws for one

#include "lnxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "globals.h"
#include "engine-settings.h"
#include "areachoice.h"
#include "inputstate.h"
#include "image.h"
#include "util.h"
#include "osspec.h"
#include "stack.h"

#include "lnxdc.h"
#include "lnx-portal.h"
#include "graphics_util.h"
#include "nomemory.h"

#include <gdk/gdkkeysyms.h>

////////////////////////////////////////////////////////////////////////////////

// Whether the X server has a picture of its screen. The one in a Wayland session (Xwayland)
// has none: there each window has its own, and only the compositor puts them together
static bool OXTX11HasPictureOfScreen(x11::Display *p_display, x11::Window p_root)
{
    gdk_error_trap_push();
    x11::XImage *t_pixel;
    t_pixel = x11::XGetImage(p_display, p_root, 0, 0, 1, 1, AllPlanes, ZPixmap);
    OXTLinuxForgetTrappedErrors();
    if (t_pixel == NULL)
        return false;

    XDestroyImage(t_pixel);
    return true;
}

// The outline of what the user draws, in the window that shows it: XORed, so that drawing it
// again takes it away
class OXTLinuxAreaChoice: public OXTAreaChoice
{
public:
    // The window is the screen itself, whose pixels are inverted, or one that can be seen
    // through and has nothing in it: there the outline is of black and white dashes
    OXTLinuxAreaChoice(GdkDisplay *p_display, GdkWindow *p_window, bool p_is_screen)
    {
        m_display = x11::gdk_x11_display_get_xdisplay(p_display);
        m_window = x11::gdk_x11_drawable_get_xid(p_window);

        x11::XGCValues t_values;
        t_values.function = GXxor;
        t_values.foreground = p_is_screen ? ~0UL : 0xFFFFFFFFUL;
        t_values.background = 0xFF000000UL;
        t_values.line_style = p_is_screen ? LineSolid : LineDoubleDash;
        t_values.subwindow_mode = IncludeInferiors;
        m_gc = x11::XCreateGC(m_display, m_window, GCFunction | GCForeground | GCBackground | GCLineStyle | GCSubwindowMode, &t_values);

        // (Where the window begins on the screen)
        gdk_window_get_origin(p_window, &m_x, &m_y);
    }

    virtual ~OXTLinuxAreaChoice(void)
    {
        x11::XFreeGC(m_display, m_gc);
    }

protected:
    virtual void InvertOutline(const OXTRectangle& p_area)
    {
        x11::XDrawRectangle(m_display, m_window, m_gc, p_area.x - m_x, p_area.y - m_y, p_area.width - 1, p_area.height - 1);
    }

private:
    x11::Display *m_display;
    x11::Window m_window;
    x11::GC m_gc;
    gint m_x;
    gint m_y;
};

// Whether that is something the user does with the mouse or the keyboard while drawing. (What
// has come for another window before is none of that)
static bool OXTLinuxIsForAreaChoice(GdkEvent *p_event, void *p_window)
{
    switch (p_event->type)
    {
        case GDK_KEY_PRESS:
        case GDK_KEY_RELEASE:
            return true;

        case GDK_MOTION_NOTIFY:
        case GDK_BUTTON_PRESS:
        case GDK_2BUTTON_PRESS:
        case GDK_3BUTTON_PRESS:
        case GDK_BUTTON_RELEASE:
        case GDK_SCROLL:
        case GDK_GRAB_BROKEN:
            return p_event->any.window == p_window;

        default:
            return false;
    }
}

// Opens a window that can be seen through over all of the screen. NULL when windows can't be
// seen through here
static GdkWindow *OXTLinuxOpenWindowOverScreen(GdkDisplay *p_display, GdkWindow *p_root)
{
    x11::Display *t_display;
    t_display = x11::gdk_x11_display_get_xdisplay(p_display);
    x11::Window t_root;
    t_root = x11::gdk_x11_drawable_get_xid(p_root);

    x11::XVisualInfo t_visual;
    if (!x11::XMatchVisualInfo(t_display, x11::XDefaultScreen(t_display), 32, TrueColor, &t_visual))
        return NULL;

    // (The window manager leaves it alone)
    x11::XSetWindowAttributes t_attributes;
    memset(&t_attributes, 0, sizeof(t_attributes));
    t_attributes.override_redirect = True;
    t_attributes.background_pixel = 0;
    t_attributes.border_pixel = 0;
    t_attributes.colormap = x11::XCreateColormap(t_display, t_root, t_visual.visual, AllocNone);

    // One that has the size of the screen, or of a monitor, is taken for a program that wants to
    // have it for itself: GNOME hides its bar then, and the user could not draw around that.
    // (Not GDK makes it, because that paints its windows itself, and with GTK 3 the compositor
    // does not show one before)
    x11::Window t_over_screen;
    t_over_screen = x11::XCreateWindow(t_display, t_root, -1, -1, gdk_window_get_width(p_root) + 2, gdk_window_get_height(p_root) + 2, 0,
                                       32, InputOutput, t_visual.visual, CWOverrideRedirect | CWBackPixel | CWBorderPixel | CWColormap,
                                       &t_attributes);
    x11::XFreeColormap(t_display, t_attributes.colormap);

    GdkWindow *t_window;
    t_window = x11::gdk_x11_window_foreign_new_for_display(p_display, t_over_screen);
    if (t_window == NULL)
    {
        x11::XDestroyWindow(t_display, t_over_screen);
        return NULL;
    }

    // (Sway, for one, gives the keyboard to such a window, unless it is of a type that has no
    // use for it)
    gdk_window_set_type_hint(t_window, GDK_WINDOW_TYPE_HINT_UTILITY);

    // (Before something is drawn in it, it is not on the screen for the compositor)
    x11::XMapWindow(t_display, t_over_screen);
    x11::XClearWindow(t_display, t_over_screen);
    return t_window;
}

bool OXTScreenDC::LetUserDrawArea(GdkDisplay *p_display, GdkWindow *p_root, OXTRectangle& r_area)
{
    // An X server without a picture of its screen shows nothing of what is drawn on it, and
    // hears of the mouse only where that is over a window. So there is one everywhere then
    GdkWindow *t_over_screen;
    t_over_screen = NULL;
    if (!OXTX11HasPictureOfScreen(x11::gdk_x11_display_get_xdisplay(p_display), x11::gdk_x11_drawable_get_xid(p_root)))
        t_over_screen = OXTLinuxOpenWindowOverScreen(p_display, p_root);

    bool t_success;
    t_success = LetUserDrawAreaInWindow(p_display, t_over_screen != NULL ? t_over_screen : p_root, t_over_screen == NULL, r_area);

    if (t_over_screen != NULL)
    {
        x11::XDestroyWindow(x11::gdk_x11_display_get_xdisplay(p_display), x11::gdk_x11_drawable_get_xid(t_over_screen));
        g_object_unref(t_over_screen);
    }
    gdk_display_flush(p_display);
    return t_success;
}

bool OXTScreenDC::LetUserDrawAreaInWindow(GdkDisplay *p_display, GdkWindow *p_window, bool p_is_screen, OXTRectangle& r_area)
{
    // Switch to a box drawing cursor and take control of the pointer
    // MDW bugfix_17257
    GdkCursor *t_cursor;
    t_cursor = gdk_cursor_new_from_name(p_display, "crosshair");

    bool t_grabbed;
    t_grabbed = gdk_pointer_grab(p_window, False,
                                 GdkEventMask(GDK_POINTER_MOTION_MASK|GDK_BUTTON_PRESS_MASK|GDK_BUTTON_RELEASE_MASK),
                                 NULL, t_cursor, GDK_CURRENT_TIME) == GDK_GRAB_SUCCESS;
    if (t_cursor != NULL)
        gdk_cursor_unref(t_cursor);
    if (!t_grabbed)
        return false;

    // (the stack that has the mouse, as far as the engine has heard)
    GdkWindow *t_stack_window;
    t_stack_window = NULL;
    if (OXTInputGetMouseStack() != nil && OXTInputGetMouseStack()->getwindow() != NULL)
        t_stack_window = GDK_WINDOW(g_object_ref(OXTInputGetMouseStack()->getwindow()));

    // What comes for the stacks meanwhile waits until this is over, but for what is to be
    // painted
    OXTLinuxAreaChoice t_choice(p_display, p_window, p_is_screen);
    while (!t_choice.IsDone())
    {
        gdk_display_sync(p_display);
        OXTS_answerendsignal();
        if (OXTEngineIsQuitting())
        {
            t_choice.Cancel();
            break;
        }
        expose();

        GdkEvent *t_event;
        if (!GetFilteredEvent(OXTLinuxIsForAreaChoice, t_event, p_window, false))
        {
#ifdef _LINUX_GTK3
            // GDK 3 keeps the last of a row of mouse moves back until the
            // window they are for draws its next frame. This one never
            // does, so the rectangle stayed one move behind: ask where
            // the mouse is, before waiting for more.
            gint t_mouse_x, t_mouse_y;
            gdk_display_get_pointer(p_display, NULL, &t_mouse_x, &t_mouse_y, NULL);
            t_choice.Move(OXTPointMake(t_mouse_x, t_mouse_y));
            gdk_display_flush(p_display);
#endif
            EnqueueGdkEvents(true);
            continue;
        }

        switch (t_event->type)
        {
            case GDK_KEY_PRESS:
                OXTInputSetEventTime(gdk_event_get_time(t_event));
                if (t_event->key.keyval == GDK_KEY_Escape)
                    t_choice.Cancel();
                break;

            case GDK_MOTION_NOTIFY:
                OXTInputSetEventTime(gdk_event_get_time(t_event));
                t_choice.Move(OXTPointMake(t_event->motion.x_root, t_event->motion.y_root));
                break;

            case GDK_BUTTON_PRESS:
                OXTInputSetEventTime(gdk_event_get_time(t_event));
                t_choice.Press(OXTPointMake(t_event->button.x_root, t_event->button.y_root));
                break;

            case GDK_BUTTON_RELEASE:
                OXTInputSetEventTime(gdk_event_get_time(t_event));
                if (!t_choice.Release(OXTPointMake(t_event->button.x_root, t_event->button.y_root)) && t_stack_window != NULL)
                {
                    // It went down in a stack before this began, which hears that it
                    // is up when this is over
                    GdkEvent *t_release;
                    t_release = gdk_event_copy(t_event);
                    g_object_unref(t_release->button.window);
                    t_release->button.window = GDK_WINDOW(g_object_ref(t_stack_window));
                    EnqueueEvent(t_release);
                }
                break;

            case GDK_GRAB_BROKEN:
                t_choice.Cancel();
                break;

            default:
                break;
        }

        // The event needs to be released
        gdk_event_free(t_event);
    }

    if (t_stack_window != NULL)
        g_object_unref(t_stack_window);

    // Release the grabs and other resources that were acquired
    gdk_display_pointer_ungrab(p_display, GDK_CURRENT_TIME);
    gdk_display_flush(p_display);

    if (t_choice.IsCancelled())
        return false;
    r_area = t_choice.GetArea();
    return true;
}

// The window at that place of the screen
static x11::Window OXTX11GetWindowAt(GdkDisplay *p_display, GdkWindow *p_root, int p_x, int p_y)
{
    // This is done using Xlib calls because there are no suitable
    // equivalents in GDK (it can only return windows beloning to this
    // application when mapping coordinates to a window).
    x11::Display *t_display;
    t_display = x11::gdk_x11_display_get_xdisplay(p_display);

    x11::Window t_root;
    t_root = x11::gdk_x11_drawable_get_xid(p_root);

    // Grab the server to prevent pointer movement during this operation
    x11::XGrabServer(t_display);

    // Warp the pointer to the coordinates specified by the user and get
    // the child window at that point
    int t_old_x, t_old_y, t_new_x, t_new_y, t_window_x, t_window_y;
    unsigned int t_state;
    x11::Window t_at_root, t_window;
    x11::XQueryPointer(t_display, t_root, &t_at_root, &t_window, &t_old_x, &t_old_y, &t_window_x, &t_window_y, &t_state);
    x11::XWarpPointer(t_display, None, t_root, 0, 0, 0, 0, p_x, p_y);
    x11::XQueryPointer(t_display, t_root, &t_at_root, &t_window, &t_new_x, &t_new_y, &t_window_x, &t_window_y, &t_state);

    // If no child window, use the screen's root window instead
    if (t_window == None)
        t_window = t_at_root;

    // What is at the top there can be the frame that a window manager has put around a
    // window. Unless the control key is down it is the window in it
    if (!(OXTInputGetModifiers() & MS_CONTROL))
    {
        x11::Window t_child;
        x11::XQueryPointer(t_display, t_window, &t_at_root, &t_child, &t_new_x, &t_new_y, &t_window_x, &t_window_y, &t_state);
        if (t_child != None)
            t_window = t_child;
    }

    // Restore the pointer location and ungrab the server
    x11::XWarpPointer(t_display, None, t_root, 0, 0, 0, 0, t_old_x, t_old_y);
    x11::XUngrabServer(t_display);

    return t_window;
}

// Where a window is on its screen, without what a window manager puts around it. False when
// there is no such window
static bool OXTX11GetWindowArea(GdkDisplay *p_display, x11::Window p_window, OXTRectangle& r_area)
{
    GdkWindow *t_window;
    t_window = x11::gdk_x11_window_foreign_new_for_display(p_display, p_window);
    if (t_window == NULL)
        return false;

    gint t_x, t_y;
    gdk_window_get_origin(t_window, &t_x, &t_y);
    r_area = OXTRectangleMake(t_x, t_y, gdk_window_get_width(t_window), gdk_window_get_height(t_window));

    // Release the reference to the window that we created
    g_object_unref(t_window);
    return true;
}

////////////////////////////////////////////////////////////////////////////////

// In a session where the X server has no picture of its screen (OXTX11HasPictureOfScreen) one is
// put together from those of the windows. It can't have the desktop in it, nor what programs
// show that don't use X11

// A window that is directly on the screen, and can be seen there unless others are in front
struct OXTX11WindowOnScreen
{
    x11::Window window;
    int depth;

    // Where it is
    OXTRectangle area;

    // The window in it that a program has made, and where that is. It is the same one, unless
    // the window manager has put a frame around it
    x11::Window client;
    OXTRectangle client_area;

    // Where it is with what the window manager shows around it, but for its shadow
    OXTRectangle frame_area;

    // Whether that program is this one
    bool is_ours;
};

// Looks for the window that a program has made: p_window, or one in it. A window manager keeps
// on it what state it is in, but not on those that it leaves alone, as menus: there is none then
static x11::Window OXTX11GetClient(x11::Display *p_display, x11::Window p_window, x11::Atom p_state_atom, int p_depth, bool& r_is_iconic)
{
    x11::Atom t_type;
    int t_format;
    unsigned long t_count, t_rest;
    unsigned char *t_state;
    t_state = NULL;
    if (x11::XGetWindowProperty(p_display, p_window, p_state_atom, 0, 2, False, p_state_atom, &t_type, &t_format, &t_count, &t_rest, &t_state) == Success &&
        t_state != NULL)
    {
        bool t_is_client;
        t_is_client = t_type == p_state_atom && t_format == 32 && t_count != 0;
        if (t_is_client)
            r_is_iconic = *reinterpret_cast<long *>(t_state) == IconicState;
        x11::XFree(t_state);
        if (t_is_client)
            return p_window;
    }

    x11::Window t_client;
    t_client = None;
    x11::Window t_root, t_parent, *t_children;
    unsigned int t_child_count;
    if (p_depth > 1 && x11::XQueryTree(p_display, p_window, &t_root, &t_parent, &t_children, &t_child_count) && t_children != NULL)
    {
        for (unsigned int i = 0; i < t_child_count && t_client == None; i++)
            t_client = OXTX11GetClient(p_display, t_children[i], p_state_atom, p_depth - 1, r_is_iconic);
        x11::XFree(t_children);
    }
    return t_client;
}

// Where a window that is at p_area is with what the window manager shows around it. The frame
// can be larger, when it has the shadow in it
static OXTRectangle OXTX11GetFrameArea(GdkDisplay *p_display, x11::Window p_client, const OXTRectangle& p_area)
{
    x11::Atom t_type;
    int t_format;
    unsigned long t_count, t_rest;
    unsigned char *t_property;
    t_property = NULL;
    OXTRectangle t_area;
    t_area = p_area;
    if (x11::XGetWindowProperty(x11::gdk_x11_display_get_xdisplay(p_display), p_client,
                                x11::gdk_x11_atom_to_xatom_for_display(p_display, gdk_atom_intern_static_string("_NET_FRAME_EXTENTS")),
                                0, 4, False, AnyPropertyType, &t_type, &t_format, &t_count, &t_rest, &t_property) == Success &&
        t_property != NULL)
    {
        // (on the left, on the right, at the top and at the bottom)
        const long *t_extents;
        t_extents = reinterpret_cast<const long *>(t_property);
        if (t_format == 32 && t_count == 4)
            t_area = OXTRectangleMake(p_area.x - t_extents[0], p_area.y - t_extents[2],
                                     p_area.width + t_extents[0] + t_extents[1], p_area.height + t_extents[2] + t_extents[3]);
        x11::XFree(t_property);
    }
    return t_area;
}

// Looks at a window, for a picture of it. False when it has none
static bool OXTX11GetWindowWithPicture(x11::Display *p_display, x11::Window p_window, OXTX11WindowOnScreen& r_window)
{
    x11::XWindowAttributes t_attributes;
    if (!x11::XGetWindowAttributes(p_display, p_window, &t_attributes) || t_attributes.map_state != IsViewable || t_attributes.c_class != InputOutput)
        return false;

    r_window.window = p_window;
    r_window.depth = t_attributes.depth;
    r_window.area = OXTRectangleMake(t_attributes.x + t_attributes.border_width, t_attributes.y + t_attributes.border_width,
                                    t_attributes.width, t_attributes.height);
    r_window.client = p_window;
    r_window.client_area = r_window.area;
    r_window.frame_area = r_window.area;
    r_window.is_ours = false;
    return true;
}

// Looks at a window that is directly on the screen. False when it can't be seen there
static bool OXTX11GetWindowOnScreen(GdkDisplay *p_display, x11::Window p_window, OXTX11WindowOnScreen& r_window)
{
    x11::Display *t_display;
    t_display = x11::gdk_x11_display_get_xdisplay(p_display);
    if (!OXTX11GetWindowWithPicture(t_display, p_window, r_window))
        return false;

    x11::Atom t_state_atom;
    t_state_atom = x11::gdk_x11_atom_to_xatom_for_display(p_display, gdk_atom_intern_static_string("WM_STATE"));

    x11::Window t_client;
    bool t_is_iconic;
    t_is_iconic = false;
    t_client = OXTX11GetClient(t_display, p_window, t_state_atom, 3, t_is_iconic);

    // (GNOME and KDE leave the windows that are minimized, or on another workspace, where they
    // were, as far as the X server knows)
    if (t_is_iconic)
        return false;

    if (t_client != None && t_client != p_window)
    {
        OXTX11WindowOnScreen t_inner;
        int t_x, t_y;
        x11::Window t_child;
        if (!OXTX11GetWindowWithPicture(t_display, t_client, t_inner) ||
            !x11::XTranslateCoordinates(t_display, t_client, p_window, 0, 0, &t_x, &t_y, &t_child))
            return false;
        r_window.client = t_client;
        r_window.client_area = OXTRectangleMake(r_window.area.x + t_x, r_window.area.y + t_y, t_inner.area.width, t_inner.area.height);
        r_window.frame_area = OXTU_intersect_rect(OXTX11GetFrameArea(p_display, t_client, r_window.client_area), r_window.area);
    }

    // (GDK also knows windows of other programs, while they are looked at)
    GdkWindow *t_window;
    t_window = x11::gdk_x11_window_lookup_for_display(p_display, r_window.client);
    r_window.is_ours = t_window != NULL && gdk_window_get_window_type(t_window) != GDK_WINDOW_FOREIGN;
    return true;
}

// The windows that can be seen on the screen, from the one at the bottom to the one in front
static void OXTX11GetWindowsOnScreen(GdkDisplay *p_display, x11::Window p_root, OXTAutoArray<OXTX11WindowOnScreen>& r_windows)
{
    x11::Window t_root, t_parent, *t_windows;
    unsigned int t_count;
    if (!x11::XQueryTree(x11::gdk_x11_display_get_xdisplay(p_display), p_root, &t_root, &t_parent, &t_windows, &t_count) || t_windows == NULL)
        return;

    for (unsigned int i = 0; i < t_count; i++)
    {
        OXTX11WindowOnScreen t_window;
        if (OXTX11GetWindowOnScreen(p_display, t_windows[i], t_window))
            OXTOrTellScript(r_windows.Push(t_window));
    }
    x11::XFree(t_windows);
}

// A pixel of a window over what is below it. The colors of the window are multiplied by its
// alpha already. In what comes out the alpha says whose it is: 255 when it is a window of this
// program that is seen there, and 0 when it is not
static uint32_t OXTX11PutPixelOver(uint32_t p_pixel, uint32_t p_below, bool p_is_ours, bool p_is_others)
{
    uint8_t t_red, t_green, t_blue, t_ours;
    OXTGPixelUnpackNative(p_below, t_red, t_green, t_blue, t_ours);

    // (With less the window only casts its shadow there)
    uint32_t t_alpha;
    t_alpha = p_pixel >> 24;
    if (p_is_ours && t_alpha != 0)
        t_ours = 255;
    else if (p_is_others && t_alpha >= 192)
        t_ours = 0;

    uint32_t t_rest;
    t_rest = 255 - t_alpha;
    return OXTGPixelPackNative(OXTU_min(((p_pixel >> 16) & 0xFF) + t_red * t_rest / 255, 255U),
                              OXTU_min(((p_pixel >> 8) & 0xFF) + t_green * t_rest / 255, 255U),
                              OXTU_min((p_pixel & 0xFF) + t_blue * t_rest / 255, 255U),
                              t_ours);
}

// Draws what a window shows into the image of an area
static void OXTX11DrawWindow(x11::Display *p_display, const OXTX11WindowOnScreen& p_window, const OXTRectangle& p_area, OXTImageBitmap *x_image)
{
    if (p_window.depth != 24 && p_window.depth != 32)
        return;

    OXTRectangle t_part;
    t_part = OXTU_intersect_rect(p_area, p_window.area);
    if (t_part.width == 0 || t_part.height == 0)
        return;

    x11::XImage *t_picture;
    t_picture = x11::XGetImage(p_display, p_window.window, t_part.x - p_window.area.x, t_part.y - p_window.area.y,
                               t_part.width, t_part.height, AllPlanes, ZPixmap);
    if (t_picture == NULL)
        return;

    for (int y = 0; y < t_part.height; y++)
        for (int x = 0; x < t_part.width; x++)
        {
            int t_x, t_y;
            t_x = t_part.x + x;
            t_y = t_part.y + y;

            // (KDE draws what is around a window itself, and leaves the frame empty. So black
            // is nothing there, when the frame can't be transparent)
            uint32_t t_pixel;
            t_pixel = XGetPixel(t_picture, x, y);
            if (p_window.depth == 24)
                t_pixel = (t_pixel & 0xFFFFFF) != 0 || OXTU_point_in_rect(p_window.client_area, t_x, t_y) ? t_pixel | 0xFF000000 : 0;

            OXTImageBitmapSetPixel(x_image, t_x - p_area.x, t_y - p_area.y,
                                  OXTX11PutPixelOver(t_pixel, OXTImageBitmapGetPixel(x_image, t_x - p_area.x, t_y - p_area.y),
                                                    p_window.is_ours && OXTU_point_in_rect(p_window.frame_area, t_x, t_y), !p_window.is_ours));
        }

    XDestroyImage(t_picture);
}

// The window in front at that place of the screen, as OXTX11GetWindowAt finds it where the X
// server knows of the mouse everywhere and can move it. Of what the window manager shows around
// a window the window itself need not have a picture: then it is the root, and x_area becomes
// where to find it there
static x11::Window OXTX11FindWindowAt(GdkDisplay *p_display, x11::Window p_root, OXTRectangle& x_area)
{
    OXTAutoArray<OXTX11WindowOnScreen> t_windows;
    gdk_error_trap_push();
    OXTX11GetWindowsOnScreen(p_display, p_root, t_windows);
    OXTLinuxForgetTrappedErrors();

    for (uindex_t i = t_windows.Size(); i > 0; i--)
    {
        const OXTX11WindowOnScreen& t_window = t_windows[i - 1];
        if (!OXTU_point_in_rect(t_window.frame_area, x_area.x, x_area.y))
            continue;
        if (!(OXTInputGetModifiers() & MS_CONTROL) && OXTU_point_in_rect(t_window.client_area, x_area.x, x_area.y))
            return t_window.client;
        x_area = t_window.frame_area;
        break;
    }
    return p_root;
}

// An image of what windows show in an area of the screen: the one that is at p_window_area, or
// all of them if p_window is the root. Black is where there is none. r_is_ours says whether
// nothing but windows of this program is there
static OXTImageBitmap *OXTX11GetImageOfWindows(GdkDisplay *p_display, x11::Window p_root, x11::Window p_window, const OXTRectangle& p_window_area, const OXTRectangle& p_area, bool& r_is_ours)
{
    OXTImageBitmap *t_image;
    if (!OXTImageBitmapCreate(p_area.width, p_area.height, t_image))
        return nil;
    OXTImageBitmapSet(t_image, OXTGPixelPackNative(0, 0, 0, 0));

    // (a window can go away at any time)
    gdk_error_trap_push();

    OXTAutoArray<OXTX11WindowOnScreen> t_windows;
    OXTX11WindowOnScreen t_window;
    if (p_window == p_root)
        OXTX11GetWindowsOnScreen(p_display, p_root, t_windows);
    else if (OXTX11GetWindowWithPicture(x11::gdk_x11_display_get_xdisplay(p_display), p_window, t_window))
    {
        t_window.area = p_window_area;
        t_window.client_area = p_window_area;
        OXTOrTellScript(t_windows.Push(t_window));
    }

    for (uindex_t i = 0; i < t_windows.Size(); i++)
        OXTX11DrawWindow(x11::gdk_x11_display_get_xdisplay(p_display), t_windows[i], p_area, t_image);

    OXTLinuxForgetTrappedErrors();

    // (the alpha has done what it was for)
    r_is_ours = true;
    for (uindex_t y = 0; y < t_image->height; y++)
        for (uindex_t x = 0; x < t_image->width; x++)
        {
            uint8_t t_red, t_green, t_blue, t_ours;
            OXTGPixelUnpackNative(OXTImageBitmapGetPixel(t_image, x, y), t_red, t_green, t_blue, t_ours);
            if (t_ours == 0)
                r_is_ours = false;
            OXTImageBitmapSetPixel(t_image, x, y, OXTGPixelPackNative(t_red, t_green, t_blue, 255));
        }
    return t_image;
}

////////////////////////////////////////////////////////////////////////////////

// An image of what is in an area of the screen. Nil when it can't be made
static OXTImageBitmap *OXTLinuxGetImageOfScreen(GdkWindow *p_root, const OXTRectangle& p_area)
{
    // FG-2014-08-05: [[ Bugfix 13032 ]]
    // We need to pre-create the pixbuf to ensure we get one with alpha.
    GdkPixbuf *t_picture;
#ifdef _LINUX_GTK3
    // (GDK 3 makes the pixbuf itself, with alpha only if the window has it)
    t_picture = gdk_pixbuf_get_from_window(p_root, p_area.x, p_area.y, p_area.width, p_area.height);
    if (t_picture != NULL && gdk_pixbuf_get_n_channels(t_picture) != 4)
    {
        GdkPixbuf *t_with_alpha;
        t_with_alpha = gdk_pixbuf_add_alpha(t_picture, FALSE, 0, 0, 0);
        g_object_unref(t_picture);
        t_picture = t_with_alpha;
    }
#else
    t_picture = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, p_area.width, p_area.height);
    t_picture = gdk_pixbuf_get_from_drawable(t_picture, p_root, NULL, p_area.x, p_area.y, 0, 0, p_area.width, p_area.height);
#endif
    if (t_picture == NULL)
        return nil;

    OXTImageBitmap *t_image;
    t_image = nil;
    if (!OXTImageBitmapCreateWithGdkPixbuf(t_picture, t_image))
        t_image = nil;
    g_object_unref(t_picture);
    return t_image;
}

// The image of an area of the screen, from a picture of all of it that the desktop has made.
// Nil when it is not one of this screen
static OXTImageBitmap *OXTLinuxGetImageOfPicture(OXTImageBitmap *p_picture, GdkScreen *p_screen, const OXTRectangle& p_area)
{
    int t_width, t_height;
    t_width = gdk_screen_get_width(p_screen);
    t_height = gdk_screen_get_height(p_screen);

    // (It has more pixels than the screen when the desktop shows what programs draw with X11
    // larger than they do, on a screen with many)
    if (fabs(p_picture->width / (double)t_width - p_picture->height / (double)t_height) > 0.01)
        return nil;

    OXTImageBitmap *t_image;
    if (!OXTImageBitmapCreate(p_area.width, p_area.height, t_image))
        return nil;

    // Black is where the picture has nothing, as beside a screen that is smaller than another
    OXTImageBitmapSet(t_image, OXTGPixelPackNative(0, 0, 0, 255));

    bool t_is_scaled;
    t_is_scaled = p_picture->width != (uindex_t)t_width || p_picture->height != (uindex_t)t_height;

    OXTGContextRef t_context;
    OXTGImageRef t_picture;
    if (OXTGContextCreateWithRaster(OXTImageBitmapGetOXTGRaster(t_image, true), t_context))
    {
        if (OXTGImageCreateWithRasterNoCopy(OXTImageBitmapGetOXTGRaster(p_picture, true), t_picture))
        {
            OXTGContextDrawImage(t_context, t_picture, OXTGRectangleMake(-p_area.x, -p_area.y, t_width, t_height),
                                t_is_scaled ? kOXTGImageFilterHigh : kOXTGImageFilterNone);
            OXTGImageRelease(t_picture);
        }
        OXTGContextRelease(t_context);
    }
    return t_image;
}

OXTImageBitmap *OXTScreenDC::snapshot(OXTRectangle &r, uint4 window, OXTStringRef displayname, OXTPoint *size)
{
    return Snapshot(r, window, displayname, size, nil);
}

OXTImageBitmap *OXTScreenDC::snapshotforscript(OXTRectangle &r, uint4 window, OXTStringRef displayname, OXTPoint *size, OXTSnapshotOutcome& r_outcome)
{
    r_outcome = kOXTSnapshotOutcomeComplete;
    return Snapshot(r, window, displayname, size, &r_outcome);
}

OXTImageBitmap *OXTScreenDC::Snapshot(OXTRectangle& x_area, uint32_t p_window, OXTStringRef p_display_name, const OXTPoint *p_size, OXTSnapshotOutcome *r_outcome)
{
    GdkDisplay *t_display;
    t_display = dpy;

    // Are we connecting to a different display?
    if (p_display_name != nil)
    {
        OXTAutoStringRefAsSysString t_displayname;
        if (!t_displayname.Lock(p_display_name))
            return nil;
        t_display = OXTLinuxOpenDisplay(*t_displayname);
        if (t_display == NULL)
            return nil;
    }

    OXTImageBitmap *t_image;
    t_image = SnapshotOfDisplay(t_display, x_area, p_window, r_outcome);

    // Close the connection to the display
    if (p_display_name != nil)
        gdk_display_close(t_display);

    // Do any scaling that is required to satisfy the specified size
    if (t_image != nil && p_size != nil &&
        ((uint32_t)p_size->x != t_image->width || (uint32_t)p_size->y != t_image->height))
    {
        OXTImageBitmap *t_scaled;
        t_scaled = nil;
        if (!OXTImageScaleBitmap(t_image, p_size->x, p_size->y, INTERPOLATION_BILINEAR, t_scaled))
            t_scaled = nil;
        OXTImageFreeBitmap(t_image);
        t_image = t_scaled;
    }

    return t_image;
}

OXTImageBitmap *OXTScreenDC::SnapshotOfDisplay(GdkDisplay *p_display, OXTRectangle& x_area, uint32_t p_window, OXTSnapshotOutcome *r_outcome)
{
    GdkScreen *t_screen;
    t_screen = gdk_display_get_default_screen(p_display);

    GdkWindow *t_root;
    t_root = gdk_screen_get_root_window(t_screen);

    // Ensure that we are up-to-date with the window server
    gdk_display_sync(p_display);

    // OXT-Beyond: [[ HiDPI ]] A rectangle (of the screen or of the window) is
    // given in logical coords: take that area at the screen's pixels.
    if (x_area.x != -32768)
        x_area = logicaltoscreenrect(x_area);
    else if (p_window != 0)
        x_area = kOXTEmptyRectangle;
    else if (!LetUserDrawArea(p_display, t_root, x_area))
        return nil;

    x11::Window t_root_window, t_window;
    t_root_window = x11::gdk_x11_drawable_get_xid(t_root);
    t_window = t_root_window;

    bool t_has_picture;
    t_has_picture = OXTX11HasPictureOfScreen(x11::gdk_x11_display_get_xdisplay(p_display), t_root_window);

    OXTRectangle t_window_area;
    t_window_area = kOXTEmptyRectangle;

    // A window as a whole, the one that the user has clicked on, or an area of one
    if (p_window != 0 || x_area.width == 0 || x_area.height == 0)
    {
        t_window = p_window;
        if (t_window == 0 && t_has_picture)
            t_window = OXTX11GetWindowAt(p_display, t_root, x_area.x, x_area.y);
        else if (t_window == 0)
            t_window = OXTX11FindWindowAt(p_display, t_root_window, x_area);

        if (!OXTX11GetWindowArea(p_display, t_window, t_window_area))
            return nil;

        if (x_area.width == 0 || x_area.height == 0)
            x_area = OXTU_clip_rect(t_window_area, 0, 0, gdk_screen_get_width(t_screen), gdk_screen_get_height(t_screen));
        else
            x_area = OXTRectangleOffset(x_area, t_window_area.x, t_window_area.y);
    }

    // Clip to the device boundaries
    x_area = OXTU_clip_rect(x_area, 0, 0, device_getwidth(), device_getheight());

    // Nothing more to do if the rectangle is degenerate
    if (x_area.width == 0 || x_area.height == 0)
        return nil;

    if (t_has_picture)
        return OXTLinuxGetImageOfScreen(t_root, x_area);

    OXTImageBitmap *t_image;
    bool t_is_ours;
    t_image = OXTX11GetImageOfWindows(p_display, t_root_window, t_window, t_window_area, x_area, t_is_ours);
    if (t_image == nil || r_outcome == nil || p_display != dpy)
        return t_image;

    // A window's own picture is all there is of it, and the program needs nobody's leave to see
    // its own windows
    if (t_window != t_root_window || t_is_ours)
        return t_image;

    // The desktop has the rest, and asks the user whether it may be seen
    OXTImageBitmap *t_picture, *t_part;
    t_picture = nil;
    t_part = nil;
    OXTLinuxPortalAnswer t_answer;
    t_answer = OXTLinuxPortalTakePictureOfScreen(t_picture);
    if (t_answer == kOXTLinuxPortalAnswerYes)
    {
        t_part = OXTLinuxGetImageOfPicture(t_picture, t_screen, x_area);
        OXTImageFreeBitmap(t_picture);
    }

    if (t_part != nil)
    {
        OXTImageFreeBitmap(t_image);
        return t_part;
    }

    *r_outcome = t_answer == kOXTLinuxPortalAnswerNo ? kOXTSnapshotOutcomeNotAllowed : kOXTSnapshotOutcomeNotAvailable;
    return t_image;
}
