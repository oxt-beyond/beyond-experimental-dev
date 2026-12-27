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
#include "areachoice.h"
#include "inputstate.h"
#include "image.h"
#include "util.h"
#include "osspec.h"
#include "stack.h"

#include "lnxdc.h"
#include "graphics_util.h"

#include <gdk/gdkkeysyms.h>

////////////////////////////////////////////////////////////////////////////////

// The outline of what the user draws, on the screen itself: XORed, so that drawing it again
// takes it away
class MCLinuxAreaChoice: public MCAreaChoice
{
public:
#ifdef _LINUX_GTK3
    MCLinuxAreaChoice(GdkDisplay *p_display, GdkWindow *p_root)
    {
        m_display = x11::gdk_x11_display_get_xdisplay(p_display);
        m_root = x11::gdk_x11_window_get_xid(p_root);

        x11::XGCValues t_values;
        t_values.function = GXxor;
        t_values.foreground = ~0UL;
        t_values.subwindow_mode = IncludeInferiors;
        m_gc = x11::XCreateGC(m_display, m_root, GCFunction | GCForeground | GCSubwindowMode, &t_values);
    }

    virtual ~MCLinuxAreaChoice(void)
    {
        x11::XFreeGC(m_display, m_gc);
    }

protected:
    virtual void InvertOutline(const MCRectangle& p_area)
    {
        x11::XDrawRectangle(m_display, m_root, m_gc, p_area.x, p_area.y, p_area.width - 1, p_area.height - 1);
    }

private:
    x11::Display *m_display;
    x11::Window m_root;
    x11::GC m_gc;
#else
    MCLinuxAreaChoice(GdkDisplay *p_display, GdkWindow *p_root)
    {
        m_root = p_root;

        GdkColor t_color;
        t_color.pixel = ~0;
        m_gc = gdk_gc_new(p_root);
        gdk_gc_set_function(m_gc, GDK_XOR);
        gdk_gc_set_foreground(m_gc, &t_color);
        gdk_gc_set_subwindow(m_gc, GDK_INCLUDE_INFERIORS);
    }

    virtual ~MCLinuxAreaChoice(void)
    {
        g_object_unref(m_gc);
    }

protected:
    virtual void InvertOutline(const MCRectangle& p_area)
    {
        gdk_draw_rectangle(m_root, m_gc, FALSE, p_area.x, p_area.y, p_area.width - 1, p_area.height - 1);
    }

private:
    GdkWindow *m_root;
    GdkGC *m_gc;
#endif
};

// Whether that is something the user does with the mouse or the keyboard while drawing. (What
// has come for another window before is none of that)
static bool MCLinuxIsForAreaChoice(GdkEvent *p_event, void *p_root)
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
            return p_event->any.window == p_root;

        default:
            return false;
    }
}

// The area of the screen that a user draws, in pixels. False when the user wants none, or the
// mouse can't be had for it
bool MCScreenDC::LetUserDrawArea(GdkDisplay *p_display, GdkWindow *p_root, MCRectangle& r_area)
{
    // Switch to a box drawing cursor and take control of the pointer
    // MDW bugfix_17257
    GdkCursor *t_cursor;
    t_cursor = gdk_cursor_new_from_name(p_display, "crosshair");

    bool t_grabbed;
    t_grabbed = gdk_pointer_grab(p_root, False,
                                 GdkEventMask(GDK_POINTER_MOTION_MASK|GDK_BUTTON_PRESS_MASK|GDK_BUTTON_RELEASE_MASK),
                                 NULL, t_cursor, GDK_CURRENT_TIME) == GDK_GRAB_SUCCESS;
    if (t_cursor != NULL)
        gdk_cursor_unref(t_cursor);
    if (!t_grabbed)
        return false;

    // (the stack that has the mouse, as far as the engine has heard)
    GdkWindow *t_stack_window;
    t_stack_window = NULL;
    if (MCInputGetMouseStack() != nil && MCInputGetMouseStack()->getwindow() != NULL)
        t_stack_window = GDK_WINDOW(g_object_ref(MCInputGetMouseStack()->getwindow()));

    // What comes for the stacks meanwhile waits until this is over, but for what is to be
    // painted
    MCLinuxAreaChoice t_choice(p_display, p_root);
    while (!t_choice.IsDone())
    {
        gdk_display_sync(p_display);
        MCS_answerendsignal();
        expose();

        GdkEvent *t_event;
        if (!GetFilteredEvent(MCLinuxIsForAreaChoice, t_event, p_root, true))
        {
#ifdef _LINUX_GTK3
            // GDK 3 keeps the last of a row of mouse moves back until the
            // window they are for draws its next frame. The root window
            // never does, so the rectangle stayed one move behind: ask
            // where the mouse is.
            gint t_mouse_x, t_mouse_y;
            gdk_display_get_pointer(p_display, NULL, &t_mouse_x, &t_mouse_y, NULL);
            t_choice.Move(MCPointMake(t_mouse_x, t_mouse_y));
#endif
            continue;
        }

        switch (t_event->type)
        {
            case GDK_KEY_PRESS:
                MCInputSetEventTime(gdk_event_get_time(t_event));
                if (t_event->key.keyval == GDK_KEY_Escape)
                    t_choice.Cancel();
                break;

            case GDK_MOTION_NOTIFY:
                MCInputSetEventTime(gdk_event_get_time(t_event));
                t_choice.Move(MCPointMake(t_event->motion.x, t_event->motion.y));
                break;

            case GDK_BUTTON_PRESS:
                MCInputSetEventTime(gdk_event_get_time(t_event));
                t_choice.Press(MCPointMake(t_event->button.x, t_event->button.y));
                break;

            case GDK_BUTTON_RELEASE:
                MCInputSetEventTime(gdk_event_get_time(t_event));
                if (!t_choice.Release(MCPointMake(t_event->button.x, t_event->button.y)) && t_stack_window != NULL)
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
static x11::Window MCX11GetWindowAt(GdkDisplay *p_display, GdkWindow *p_root, int p_x, int p_y)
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
    if (!(MCInputGetModifiers() & MS_CONTROL))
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
static bool MCX11GetWindowArea(GdkDisplay *p_display, x11::Window p_window, MCRectangle& r_area)
{
    GdkWindow *t_window;
    t_window = x11::gdk_x11_window_foreign_new_for_display(p_display, p_window);
    if (t_window == NULL)
        return false;

    gint t_x, t_y;
    gdk_window_get_origin(t_window, &t_x, &t_y);
    r_area = MCRectangleMake(t_x, t_y, gdk_window_get_width(t_window), gdk_window_get_height(t_window));

    // Release the reference to the window that we created
    g_object_unref(t_window);
    return true;
}

// Whether the X server has a picture of its screen. The one in a Wayland session (Xwayland)
// has none: there each window has its own, and only the compositor puts them together
static bool MCX11HasPictureOfScreen(x11::Display *p_display, x11::Window p_root)
{
    gdk_error_trap_push();
    x11::XImage *t_pixel;
    t_pixel = x11::XGetImage(p_display, p_root, 0, 0, 1, 1, AllPlanes, ZPixmap);
    gdk_error_trap_pop();
    if (t_pixel == NULL)
        return false;

    XDestroyImage(t_pixel);
    return true;
}

// A pixel of a window over what is below it, which can't be seen through. The window's
// colors are multiplied by its alpha already
static uint32_t MCX11PutPixelOver(uint32_t p_pixel, uint32_t p_below)
{
    uint8_t t_red, t_green, t_blue, t_alpha;
    MCGPixelUnpackNative(p_below, t_red, t_green, t_blue, t_alpha);

    uint32_t t_rest;
    t_rest = 255 - (p_pixel >> 24);
    return MCGPixelPackNative(MCU_min(((p_pixel >> 16) & 0xFF) + t_red * t_rest / 255, 255U),
                              MCU_min(((p_pixel >> 8) & 0xFF) + t_green * t_rest / 255, 255U),
                              MCU_min((p_pixel & 0xFF) + t_blue * t_rest / 255, 255U),
                              255);
}

// Draws what a window that begins at p_origin shows into the image of an area
static void MCX11DrawWindow(x11::Display *p_display, x11::Window p_window, const x11::XWindowAttributes& p_attributes, MCPoint p_origin, const MCRectangle& p_area, MCImageBitmap *x_image)
{
    if (p_attributes.c_class != InputOutput || p_attributes.map_state != IsViewable ||
        (p_attributes.depth != 24 && p_attributes.depth != 32))
        return;

    MCRectangle t_part;
    t_part = MCU_intersect_rect(p_area, MCRectangleMake(p_origin.x, p_origin.y, p_attributes.width, p_attributes.height));
    if (t_part.width == 0 || t_part.height == 0)
        return;

    x11::XImage *t_picture;
    t_picture = x11::XGetImage(p_display, p_window, t_part.x - p_origin.x, t_part.y - p_origin.y,
                               t_part.width, t_part.height, AllPlanes, ZPixmap);
    if (t_picture == NULL)
        return;

    for (int y = 0; y < t_part.height; y++)
        for (int x = 0; x < t_part.width; x++)
        {
            uint32_t t_pixel;
            t_pixel = XGetPixel(t_picture, x, y);
            if (p_attributes.depth == 24)
                t_pixel |= 0xFF000000;

            int t_column, t_row;
            t_column = t_part.x - p_area.x + x;
            t_row = t_part.y - p_area.y + y;
            MCImageBitmapSetPixel(x_image, t_column, t_row,
                                  MCX11PutPixelOver(t_pixel, MCImageBitmapGetPixel(x_image, t_column, t_row)));
        }

    XDestroyImage(t_picture);
}

// An image of what a window shows in an area of the screen, or of what all windows show
// there if it is the root. Black is where there is none: the desktop, and what programs show
// that don't use X11
static MCImageBitmap *MCX11GetImageOfWindows(x11::Display *p_display, x11::Window p_root, x11::Window p_window, MCPoint p_origin, const MCRectangle& p_area)
{
    MCImageBitmap *t_image;
    if (!MCImageBitmapCreate(p_area.width, p_area.height, t_image))
        return nil;
    MCImageBitmapSet(t_image, MCGPixelPackNative(0, 0, 0, 255));

    // (a window can go away at any time)
    gdk_error_trap_push();

    x11::XWindowAttributes t_attributes;
    if (p_window != p_root)
    {
        if (x11::XGetWindowAttributes(p_display, p_window, &t_attributes))
            MCX11DrawWindow(p_display, p_window, t_attributes, p_origin, p_area, t_image);
    }
    else
    {
        // From the one at the bottom to the one in front
        x11::Window t_root, t_parent, *t_windows;
        unsigned int t_count;
        if (x11::XQueryTree(p_display, p_root, &t_root, &t_parent, &t_windows, &t_count))
        {
            for (unsigned int i = 0; i < t_count; i++)
                if (x11::XGetWindowAttributes(p_display, t_windows[i], &t_attributes))
                    MCX11DrawWindow(p_display, t_windows[i], t_attributes,
                                    MCPointMake(t_attributes.x + t_attributes.border_width, t_attributes.y + t_attributes.border_width),
                                    p_area, t_image);
            if (t_windows != NULL)
                x11::XFree(t_windows);
        }
    }

    gdk_error_trap_pop();
    return t_image;
}

// An image of what is in an area of the screen. Nil when it can't be made
static MCImageBitmap *MCLinuxGetImageOfScreen(GdkWindow *p_root, const MCRectangle& p_area)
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

    MCImageBitmap *t_image;
    t_image = nil;
    /* UNCHECKED */ MCImageBitmapCreateWithGdkPixbuf(t_picture, t_image);
    g_object_unref(t_picture);
    return t_image;
}

MCImageBitmap *MCScreenDC::snapshot(MCRectangle &r, uint4 window, MCStringRef displayname, MCPoint *size)
{
    GdkDisplay *t_display;
    t_display = dpy;

    // Are we connecting to a different display?
    if (displayname != nil)
    {
        MCAutoStringRefAsSysString t_displayname;
        t_displayname.Lock(displayname);
        t_display = gdk_display_open(*t_displayname);
        if (t_display == NULL)
            return nil;
    }

    MCImageBitmap *t_image;
    t_image = SnapshotOfDisplay(t_display, r, window);

    // Close the connection to the display
    if (displayname != nil)
        gdk_display_close(t_display);

    // Do any scaling that is required to satisfy the specified size
    if (t_image != nil && size != nil &&
        ((uint32_t)size->x != t_image->width || (uint32_t)size->y != t_image->height))
    {
        MCImageBitmap *t_scaled;
        t_scaled = nil;
        /* UNCHECKED */ MCImageScaleBitmap(t_image, size->x, size->y, INTERPOLATION_BILINEAR, t_scaled);
        MCImageFreeBitmap(t_image);
        t_image = t_scaled;
    }

    return t_image;
}

MCImageBitmap *MCScreenDC::SnapshotOfDisplay(GdkDisplay *p_display, MCRectangle& x_area, uint32_t p_window)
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
        x_area = kMCEmptyRectangle;
    else if (!LetUserDrawArea(p_display, t_root, x_area))
        return nil;

    x11::Window t_window;
    t_window = x11::gdk_x11_drawable_get_xid(t_root);

    MCRectangle t_window_area;
    t_window_area = kMCEmptyRectangle;

    // A window as a whole, the one that the user has clicked on, or an area of one
    if (p_window != 0 || x_area.width == 0 || x_area.height == 0)
    {
        t_window = p_window;
        if (t_window == 0)
            t_window = MCX11GetWindowAt(p_display, t_root, x_area.x, x_area.y);

        if (!MCX11GetWindowArea(p_display, t_window, t_window_area))
            return nil;

        if (x_area.width == 0 || x_area.height == 0)
            x_area = MCU_clip_rect(t_window_area, 0, 0, gdk_screen_get_width(t_screen), gdk_screen_get_height(t_screen));
        else
            x_area = MCRectangleOffset(x_area, t_window_area.x, t_window_area.y);
    }

    // Clip to the device boundaries
    x_area = MCU_clip_rect(x_area, 0, 0, device_getwidth(), device_getheight());

    // Nothing more to do if the rectangle is degenerate
    if (x_area.width == 0 || x_area.height == 0)
        return nil;

    x11::Display *t_display;
    t_display = x11::gdk_x11_display_get_xdisplay(p_display);
    if (!MCX11HasPictureOfScreen(t_display, x11::gdk_x11_drawable_get_xid(t_root)))
        return MCX11GetImageOfWindows(t_display, x11::gdk_x11_drawable_get_xid(t_root), t_window,
                                      MCPointMake(t_window_area.x, t_window_area.y), x_area);

    return MCLinuxGetImageOfScreen(t_root, x_area);
}
