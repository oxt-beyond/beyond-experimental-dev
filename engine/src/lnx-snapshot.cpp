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
#include "inputstate.h"
#include "image.h"
#include "util.h"
#include "osspec.h"

#include "lnxdc.h"
#include "graphics_util.h"

#include <gdk/gdkkeysyms.h>

////////////////////////////////////////////////////////////////////////////////

// The rectangle that is dragged out over the whole screen to choose what a
// snapshot takes: XORed, so that drawing it again takes it away
class MCLinuxSelectionRect
{
public:
#ifdef _LINUX_GTK3
    MCLinuxSelectionRect(GdkWindow *p_root)
    {
        m_display = x11::gdk_x11_display_get_xdisplay(gdk_window_get_display(p_root));
        m_root = x11::gdk_x11_window_get_xid(p_root);
        
        x11::XGCValues t_values;
        t_values.function = GXxor;
        t_values.foreground = ~0UL;
        t_values.subwindow_mode = IncludeInferiors;
        m_gc = x11::XCreateGC(m_display, m_root, GCFunction | GCForeground | GCSubwindowMode, &t_values);
    }
    
    ~MCLinuxSelectionRect(void)
    {
        x11::XFreeGC(m_display, m_gc);
    }
    
    void Draw(const MCRectangle& p_rect)
    {
        if (p_rect.width > 0 && p_rect.height > 0)
            x11::XDrawRectangle(m_display, m_root, m_gc, p_rect.x, p_rect.y, p_rect.width - 1, p_rect.height - 1);
    }
    
private:
    x11::Display *m_display;
    x11::Window m_root;
    x11::GC m_gc;
#else
    MCLinuxSelectionRect(GdkWindow *p_root)
    {
        m_root = p_root;
        
        GdkColor t_color;
        t_color.pixel = ~0;
        m_gc = gdk_gc_new(p_root);
        gdk_gc_set_function(m_gc, GDK_XOR);
        gdk_gc_set_foreground(m_gc, &t_color);
        gdk_gc_set_subwindow(m_gc, GDK_INCLUDE_INFERIORS);
    }
    
    ~MCLinuxSelectionRect(void)
    {
        g_object_unref(m_gc);
    }
    
    void Draw(const MCRectangle& p_rect)
    {
        gdk_draw_rectangle(m_root, m_gc, FALSE, p_rect.x, p_rect.y, p_rect.width - 1, p_rect.height - 1);
    }
    
private:
    GdkWindow *m_root;
    GdkGC *m_gc;
#endif
};

MCImageBitmap *MCScreenDC::snapshot(MCRectangle &r, uint4 window, MCStringRef displayname, MCPoint *size)
{
	GdkDisplay* t_display;
    GdkScreen* t_screen;
    GdkWindow* t_root;
    
    // Are we connecting to a different display?
    if (displayname != nil)
    {
        // Create a new connection and get the corresponding screen and root
        MCAutoStringRefAsSysString t_displayname;
        t_displayname.Lock(displayname);
        
        if ((t_display = gdk_display_open(*t_displayname)) == NULL)
        {
            // Could not open the requested display
            return NULL;
        }
        
        t_screen = gdk_display_get_default_screen(t_display);
        t_root = gdk_screen_get_root_window(t_screen);
    }
    else
    {
        // Use the current connection
        t_display = dpy;
        t_screen = gdk_display_get_default_screen(t_display);
        t_root = gdk_screen_get_root_window(t_screen);
    }
    
    // Ensure that we are up-to-date with the window server
    gdk_display_sync(t_display);
    
    // OXT-Beyond: [[ HiDPI ]] A rectangle (of the screen or of the window) or
    // a point is given in logical coords: take that area at the screen's
    // pixels.
    if (r.x != -32768)
    {
        if (r.width != 0 && r.height != 0)
            r = logicaltoscreenrect(r);
        else
        {
            MCPoint t_point;
            t_point = logicaltoscreenpoint(MCPointMake(r.x, r.y));
            r.x = t_point.x;
            r.y = t_point.y;
        }
    }
    
    // Are we going to display a selection rectangle?
    if (window == 0 && r.x == -32768)
    {
        // Switch to a box drawing cursor and take control of the pointer
		// MDW bugfix_17257
        // GdkCursor *t_cursor = gdk_cursor_new(GDK_PLUS);
        GdkCursor *t_cursor = gdk_cursor_new_from_name(dpy, "crosshair");
        if (gdk_pointer_grab(t_root, False,
                             GdkEventMask(GDK_POINTER_MOTION_MASK|GDK_BUTTON_PRESS_MASK|GDK_BUTTON_RELEASE_MASK),
                             NULL, t_cursor, GDK_CURRENT_TIME) != GDK_GRAB_SUCCESS)
        {
            // Could not grab the pointer
            return NULL;
        }
        
        // Prepare for drawing the selection rectangle
        MCRectangle t_rect(kMCEmptyRectangle);
        MCLinuxSelectionRect t_selection(t_root);
        int16_t t_start_x = 0;
        int16_t t_start_y = 0;
        bool t_drawing = false;
        bool t_done = false;
        
        // Minature event loop for handling mouse and key events while selecting
        while (!t_done)
        {
            gdk_display_sync(t_display);
            
            // Place all events onto the pending event queue
            EnqueueGdkEvents();
            
            bool t_queue = false;
            GdkEvent *t_event = NULL;
            if (pendingevents != NULL)
            {
                // Get the next event from the queue
                t_event = gdk_event_copy(pendingevents->event);
                MCEventnode *tptr = (MCEventnode *)pendingevents->remove(pendingevents);
                delete tptr;
            }
            
            // If there are no events, actively wait for one
            if (t_event == NULL)
            {
#ifdef _LINUX_GTK3
                // GDK 3 keeps the last of a row of mouse moves back until the
                // window they are for draws its next frame. The root window
                // never does, so the rectangle stayed one move behind: ask
                // where the mouse is.
                gint t_mouse_x, t_mouse_y;
                gdk_display_get_pointer(t_display, NULL, &t_mouse_x, &t_mouse_y, NULL);
                MCRectangle t_new_rect;
                t_new_rect = MCU_compute_rect(t_start_x, t_start_y, t_mouse_x, t_mouse_y);
                if (t_drawing && !MCU_equal_rect(t_new_rect, t_rect))
                {
                    t_selection.Draw(t_rect);
                    t_rect = t_new_rect;
                    t_selection.Draw(t_rect);
                    gdk_display_flush(t_display);
                }
#endif
                MCS_answerendsignal();
                g_main_context_iteration(NULL, TRUE);
                continue;
            }
            
            // Various type casts of the event structure
            GdkEventKey *t_event_key = (GdkEventKey*)t_event;
            GdkEventMotion *t_event_motion = (GdkEventMotion*)t_event;
            GdkEventButton *t_event_button = (GdkEventButton*)t_event;
            
            // What is the event?
            switch (t_event->type)
            {
                case GDK_EXPOSE:
                    // Put the event back on the queue and do an expose
                    gdk_event_put(t_event);
                    MCscreen->expose();
                    break;
                    
                case GDK_KEY_PRESS:
                    MCInputSetEventTime(gdk_event_get_time(t_event));
                    if (t_event_key->keyval == GDK_KEY_Escape)
                    {
                        if (t_drawing)
                        {
                            // Erase the selection rectangle (XOR drawing)
                            t_selection.Draw(t_rect);
                            // MDW bugfix_17257
                            // The button press no longer grabs the server, so
                            // there is nothing to release here: an unbalanced
                            // ungrab trips GDK's grab_count > 0 check.
                            // x11::gdk_x11_ungrab_server();
                        }
                        
                        // End the selection
                        t_done = true;
                    }
                    break;
                    
                case GDK_MOTION_NOTIFY:
                    MCInputSetEventTime(gdk_event_get_time(t_event));
                    if (t_drawing)
                    {
                        // Update the selection rectangle
                        t_selection.Draw(t_rect);
                        t_rect = MCU_compute_rect(t_start_x, t_start_y, t_event_motion->x, t_event_motion->y);
                        t_selection.Draw(t_rect);
                    }
                    break;
                    
                case GDK_BUTTON_PRESS:
					// MDW bugfix_17257
					// x11::gdk_x11_grab_server();
                    MCInputSetEventTime(gdk_event_get_time(t_event));
                    t_start_x = t_event_button->x;
                    t_start_y = t_event_button->y;
                    t_rect = MCU_compute_rect(t_start_x, t_start_y, t_start_x, t_start_y);
                    t_selection.Draw(t_rect);
                    t_drawing = true;
                    break;
                    
                case GDK_BUTTON_RELEASE:
                    MCInputSetEventTime(gdk_event_get_time(t_event));
					// MDW bugfix_17257
                    // setmods(t_event_button->state, 0, t_event_button->button, True);
                    t_selection.Draw(t_rect);
                    r = MCU_compute_rect(t_start_x, t_start_y, t_event_button->x, t_event_button->y);
                    if (r.width < 4 && r.height < 4)
                        r.width = r.height = 0;
 					// MDW bugfix_17257
                   // x11::gdk_x11_ungrab_server();
                    t_done = true;
                    break;
                    
                case GDK_GRAB_BROKEN:
                    t_done = true;
                    break;

				default:
					// ignore all other events
					break;
            }
            
            // The event needs to be released
            gdk_event_free(t_event);
        }
        
        // Release the grabs and other resources that were acquired
        gdk_display_pointer_ungrab(dpy, GDK_CURRENT_TIME);
        gdk_cursor_unref(t_cursor);
        gdk_display_flush(t_display);
    }
    if (r.x == -32768)
    {
        r.x = r.y = 0;
    }
    if (window != 0 || r.width == 0 || r.height == 0)
    {
        int rx, ry, wx, wy;
        unsigned int kb;
        GdkWindow *t_child;
        if (window == 0)
        {
            // This is done using Xlib calls because there are no suitable
            // equivalents in GDK (it can only return windows beloning to this
            // application when mapping coordinates to a window).
            x11::Display* dpy;
            dpy = x11::gdk_x11_display_get_xdisplay(t_display);
            x11::Window root;
            root = x11::gdk_x11_drawable_get_xid(t_root);
            
            // Grab the server to prevent pointer movement during this operation
            x11::XGrabServer(dpy);
            
            // Get the window under the pointer
            x11::Window troot, child;
            x11::XQueryPointer(dpy, root, &troot, &child, &rx, &ry, &wx, &wy, &kb);
            
            // Warp the pointer to the coordinates specified by the user and get
            // the child window at that point
			int2 oldx = rx;
			int2 oldy = ry;
            x11::XWarpPointer(dpy, None, x11::gdk_x11_drawable_get_xid(getroot()), 0, 0, 0, 0, r.x, r.y);
            x11::XQueryPointer(dpy, root, &troot, &child, &rx, &ry, &wx, &wy, &kb);
			
            // If no child window, use the screen's root window instead
            if (child == None)
				child = troot;
            
            // If the control key is not held down, do the query again
            //
            // ??? Why is this here? I can see it being necessary in the case
            // that root and troot are not on the same screen but why does it
            // depend on whether the control key is held down...?
			if (!(MCInputGetModifiers() & MS_CONTROL))
			{
                x11::Window oldchild = child;
                x11::XQueryPointer(dpy, child, &troot, &child, &rx, &ry, &wx, &wy, &kb);
				if (child == None)
					child = oldchild;
			}
            
            // Convert the X11 window to a GDK window
            t_child = x11::gdk_x11_window_foreign_new_for_display(t_display, child);
            
            // Restore the pointer location and ungrab the server
            x11::XWarpPointer(dpy, None, x11::gdk_x11_drawable_get_xid(getroot()), 0, 0, 0, 0, oldx, oldy);
            x11::XUngrabServer(dpy);
        }
        else
        {
            // Convert the X11 window to a GDK window
            t_child = x11::gdk_x11_window_foreign_new_for_display(t_display, window);
        }
        
        // Get the position and dimensions of the window
        gint x, y;
        unsigned int w, h;
        w = gdk_window_get_width(t_child);
        h = gdk_window_get_height(t_child);
        gdk_window_get_origin(t_child, &x, &y);
        
        // Are we wanting the whole window or just a specified rectangle?
        if (r.width == 0 || r.height == 0)
        {
            // Whole window
            MCU_set_rect(r, x, y, w, h);
            r = MCU_clip_rect(r, 0, 0, gdk_screen_get_width(t_screen), gdk_screen_get_height(t_screen));
        }
        else
        {
            // Rectangle within window
            r.x += x;
            r.y += y;
        }
        
        // Release the reference to the child window that we created
        g_object_unref(t_child);
    }
    
    // Clip to the device boundaries
    r = MCU_clip_rect(r, 0, 0, device_getwidth(), device_getheight());
    
    // Nothing more to do if the rectangle is degenerate
    if (r.width == 0 || r.height == 0)
        return NULL;
    
    // Get the snapshot from the root window.
    // FG-2014-08-05: [[ Bugfix 13032 ]]
    // We need to pre-create the pixbuf to ensure we get one with alpha.
    GdkPixbuf *t_image;
#ifdef _LINUX_GTK3
    // (GDK 3 makes the pixbuf itself, with alpha only if the window has it)
    t_image = gdk_pixbuf_get_from_window(t_root, r.x, r.y, r.width, r.height);
    if (t_image != NULL && gdk_pixbuf_get_n_channels(t_image) != 4)
    {
        GdkPixbuf *t_with_alpha;
        t_with_alpha = gdk_pixbuf_add_alpha(t_image, FALSE, 0, 0, 0);
        g_object_unref(t_image);
        t_image = t_with_alpha;
    }
#else
    t_image = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, r.width, r.height);
    t_image = gdk_pixbuf_get_from_drawable(t_image, t_root, NULL, r.x, r.y, 0, 0, r.width, r.height);
#endif
    
    // Abort if the pixbuf could not be captured
    if (t_image == NULL)
        return NULL;
    
    // Close the connection to the display
    if (displayname != nil)
    {
        gdk_display_close(t_display);
    }
    
    // Turn the GDK pixbuf into an engine bitmap
    MCImageBitmap *t_bitmap = nil;
    /* UNCHECKED */ MCImageBitmapCreateWithGdkPixbuf(t_image, t_bitmap);
    g_object_unref(t_image);
    
    // Do any scaling that is required to satisfy the specified size
	if (size != nil && 
	    ((uint32_t) size -> x != t_bitmap -> width ||
	     (uint32_t) size -> y != t_bitmap -> height))
	{
		MCImageBitmap *t_new_bitmap;
		MCImageScaleBitmap(t_bitmap, size -> x, size -> y, INTERPOLATION_BILINEAR, t_new_bitmap);
		MCImageFreeBitmap(t_bitmap);
		t_bitmap = t_new_bitmap;
	}

	return t_bitmap;
}
