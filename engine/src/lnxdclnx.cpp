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

//
// X ScreenDC display specific functions
//
#include "lnxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"


#include "dispatch.h"
#include "image.h"
#include "stack.h"
#include "card.h"
#include "field.h"
#include "sellst.h"
#include "util.h"

#include "debug.h"
#include "osspec.h"
#include "stacklst.h"

#include "globals.h"

#include "lnxdc.h"
#include "lnxgtkthemedrawing.h"

#include "resolution.h"

#define XK_Window_L 0xFF6C
#define XK_Window_R 0xFF6D

#include <gdk/gdkkeysyms.h>


Boolean tripleclick = False;
static Boolean dragclick;


void MCScreenDC::setupcolors()
{
	ncolors = MCU_min(gdk_visual_get_colormap_size(vis), MAX_CELLS);
	colors = new (nothrow) MCColor[ncolors];
    colornames = new (nothrow) MCStringRef[ncolors];
	allocs = new (nothrow) int2[ncolors];
	int2 i;
	for (i = 0 ; i < ncolors ; i++)
	{
        colornames[i] = MCValueRetain(kMCEmptyString);
		allocs[i] = 0;
	}
}

GdkScreen* MCScreenDC::getscreen()
{
	return gdk_visual_get_screen(vis);
}

#ifndef _LINUX_GTK3
GdkColormap* MCScreenDC::getcmap()
{
	return cmap;
}
#endif

GdkVisual* MCScreenDC::getvisual()
{
	return vis;
}

KeySym MCScreenDC::translatekeysym(KeySym sym, uint4 keycode)
{
	// Major assumption: GDK keysyms are the same as X11 keysyms
    switch (sym)
	{
	case 0:
		switch (keycode)
		{
		case 115:
			return XK_Window_L;
		case 116:
			return XK_Window_R;
		case 117:

			return XK_Menu;
		}
		break;
	case XK_L4:
	case XK_Undo:
		return XK_osfUndo;
	case XK_L10:
	case XK_apCut:
	case XK_SunCut:
		return XK_osfCut;
	case XK_L6:
	case XK_apCopy:
	case XK_SunCopy:
		return XK_osfCopy;
	case XK_L8:
	case XK_apPaste:
	case XK_SunPaste:
		return XK_osfPaste;
	case XK_Help:
		return XK_osfHelp;
	case XK_osfInsert:
	case XK_hpInsertChar:
		return XK_Insert;
	case XK_osfDelete:
	case XK_hpDeleteChar:
		return XK_Delete;
	case XK_ISO_Left_Tab: /* X11 shift-tab keysym */
	case 0x1000FF74: // HP shift-tab keysysm
		return XK_Tab;
	}
	return sym;
}

static Boolean isKeyPressed(char *km, uint1 keycode)
{
	return (km[keycode >> 3] >> (keycode & 7)) & 1;
}

bool MCScreenDC::getkeysdown(MCListRef& r_list)
{
	MCAutoListRef t_list;
	if (!MCListCreateMutable(',', &t_list))
		return false;

    // GDK keymap for mapping hardware keycodes to symbols
    GdkKeymap *t_keymap;
    t_keymap = gdk_keymap_get_for_display(dpy);
    
    // GDK does not provide a wrapper for XQueryKeymap so we have to use it
    // directly if we want to get the key state from X11.
	char km[32];
	MCmodifierstate = querymods();
    x11::XQueryKeymap(x11::gdk_x11_display_get_xdisplay(dpy), km);
    
    // Translate the engine modifiers to GDK modifiers
    gint t_mods = 0;
    if (MCmodifierstate & (MS_SHIFT|MS_CAPS_LOCK))
        t_mods |= GDK_SHIFT_MASK;
    if (MCmodifierstate & MS_CONTROL)
        t_mods |= GDK_CONTROL_MASK;
    if (MCmodifierstate & MS_MOD1)
        t_mods |= GDK_MOD1_MASK;
    if (MCmodifierstate & MS_MOD2)
        t_mods |= GDK_MOD2_MASK;
    if (MCmodifierstate & MS_MOD3)
        t_mods |= GDK_MOD3_MASK;
    if (MCmodifierstate & MS_MOD4)
        t_mods |= GDK_MOD4_MASK;
    if (MCmodifierstate & MS_MOD5)
        t_mods |= GDK_MOD5_MASK;
    
    // Loop through the list of hardware keys
    bool t_success = true;
	for (int i = 0; i < 256; i++)
	{
		if (isKeyPressed(km, i))
		{
            guint t_keyval;
            t_success = gdk_keymap_translate_keyboard_state(t_keymap, i, GdkModifierType(t_mods), 0, &t_keyval, NULL, NULL, NULL);
            
            if (t_success && t_keyval > 0)
				if (!MCListAppendInteger(*t_list, t_keyval))
					t_success = false;
            
            if (!t_success)
                break;
		}
	}

	return t_success && MCListCopy(*t_list, r_list);
}

void MCScreenDC::setmods(guint state, KeySym sym,
                         uint2 button, Boolean release)
{
	if (lockmods)
		return;

    // Set the button state
    uint2 t_buttons = 0;
    if (state & GDK_BUTTON1_MASK)
        t_buttons |= 1;
    if (state & GDK_BUTTON2_MASK)
        t_buttons |= 2;
    if (state & GDK_BUTTON3_MASK)
        t_buttons |= 4;
    if (state & GDK_BUTTON4_MASK)
        t_buttons |= 8;
    if (state & GDK_BUTTON5_MASK)
        t_buttons |= 16;
    
	if (button)
    {
        // Update the particular button
        if (release)
			MCbuttonstate = t_buttons & ~(1 << (button-1));
		else
			MCbuttonstate = t_buttons |  (1 << (button-1));
    }
	else
    {
		// Update all the buttons
        MCbuttonstate = t_buttons;
    }
    
    // Assumption: GDK keysyms and X11 keysyms have the same values
	if (sym >= XK_Shift_L && sym <= XK_Hyper_R)
		MCmodifierstate = querymods();
	else
	{
		// Convert the GDK modifier flags
        MCmodifierstate = 0;
        if (state & GDK_SHIFT_MASK)
            MCmodifierstate |= MS_SHIFT;
        if (state & GDK_LOCK_MASK)
            MCmodifierstate |= MS_CAPS_LOCK;
        if (state & GDK_CONTROL_MASK)
            MCmodifierstate |= MS_CONTROL;
        if (state & GDK_MOD1_MASK)
            MCmodifierstate |= MS_MOD1;
        if (state & GDK_MOD2_MASK)
            MCmodifierstate |= MS_MOD2;
        if (state & GDK_MOD3_MASK)
            MCmodifierstate |= MS_MOD3;
        if (state & GDK_MOD4_MASK)
            MCmodifierstate |= MS_MOD4;
        if (state & GDK_MOD5_MASK)
            MCmodifierstate |= MS_MOD5;
	}
}

extern "C"
{
void gtk_main_do_event(GdkEvent*);
}

extern void MCLinuxSetPalettesOwner(MCStack *p_owner);
extern bool MCLinuxFocusEventIsForRaise(GdkWindow *p_window, bool p_in);

// The X input focus window (XGetInputFocus), or one of its ancestors, is a
// window GDK knows: a window of this process. An ancestor counts because a
// native layer embeds the window of another X connection in a stack (the
// browser widget's CEF window, MCNativeLayerX11): with the focus in that
// window the application still has the focus. The windows are walked with an
// X error trap: the focus window can go away while this runs.
static bool focus_window_is_ours(GdkDisplay *p_display, x11::Window p_window)
{
    x11::Display *t_xdisplay = x11::gdk_x11_display_get_xdisplay(p_display);
    x11::Window t_window = p_window;
    bool t_ours = false;
    
    gdk_error_trap_push();
    // None and PointerRoot (0 and 1) are no windows
    for (int t_depth = 0; !t_ours && t_window > 1 && t_depth < 64; t_depth++)
    {
        if (x11::gdk_x11_window_lookup_for_display(p_display, t_window) != NULL)
        {
            t_ours = true;
            break;
        }
        
        x11::Window t_root, t_parent;
        x11::Window *t_children = NULL;
        unsigned int t_child_count = 0;
        if (!x11::XQueryTree(t_xdisplay, t_window, &t_root, &t_parent, &t_children, &t_child_count))
            break;
        if (t_children != NULL)
            x11::XFree(t_children);
        if (t_parent == t_root)
            break;
        t_window = t_parent;
    }
    gdk_flush();
    gdk_error_trap_pop();
    
    return t_ours;
}

// OXT-Beyond: is the stack's window one the keyboard can be given to: open,
// shown, not iconified and mapped on the screen, in a mode a window takes the
// keys in (not a menu, a popup or a tooltip).
static bool backdrop_focus_candidate(MCStack *p_stack, bool p_modal)
{
    if (p_stack == nil || !p_stack->getopened() || p_stack->isiconic() || !p_stack->isvisible(false))
        return false;

    Window_mode t_mode = p_stack->getmode();
    if (p_modal ? (t_mode != WM_MODAL && t_mode != WM_SHEET) : (t_mode < WM_TOP_LEVEL || t_mode > WM_SHEET))
        return false;

    Window t_window = p_stack->getwindow();
    return t_window != nil && gdk_window_is_viewable(t_window);
}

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
static Window backdrop_focus_target(void)
{
    MCStacknode *t_top = MCstacks != nil ? MCstacks->topnode() : nil;
    if (t_top == nil)
        return nil;

    MCStacknode *t_node = t_top;
    do
    {
        if (backdrop_focus_candidate(t_node->getstack(), true))
            return t_node->getstack()->getwindow();
        t_node = t_node->next();
    }
    while (t_node != t_top);

    if (MCtopstackptr.IsValid() && backdrop_focus_candidate(MCtopstackptr, false))
        return MCtopstackptr->getwindow();

    Window t_palette = nil;
    t_node = t_top;
    do
    {
        MCStack *t_stack = t_node->getstack();
        if (backdrop_focus_candidate(t_stack, false))
        {
            if (t_stack->getmode() != WM_PALETTE)
                return t_stack->getwindow();
            if (t_palette == nil)
                t_palette = t_stack->getwindow();
        }
        t_node = t_node->next();
    }
    while (t_node != t_top);

    return t_palette;
}

static bool motion_event_filter_fn(GdkEvent *p_event, void*)
{
    return p_event->type == GDK_MOTION_NOTIFY;
}

Boolean MCScreenDC::handle(Boolean dispatch, Boolean anyevent, Boolean& abort, Boolean& reset)
{
    // Event object. Note that GDK requires these to be disposed of after handling
    GdkEvent *t_event = NULL;
    
    // Loop until both the pending event queue and GDK event queue are empty
    abort = reset = False;
    bool t_handled = false;
    while (true || dispatch || g_main_context_pending(NULL) || gdk_events_pending())
    {
        // Place all events onto the pending event queue
        EnqueueGdkEvents();
        
        bool t_queue = false;
        if (dispatch && pendingevents != NULL)
        {
            // Get the next event from the queue
            t_event = gdk_event_copy(pendingevents->event);
            MCEventnode *tptr = (MCEventnode *)pendingevents->remove(pendingevents);
            delete tptr;
        }
        
        if (t_event == NULL)
        {
            break;
        }

        // What type of event are we dealing with?
        switch (t_event->type)
        {
            case GDK_DELETE:
            {
                MCdispatcher->wclose(t_event->any.window);
                break;
            }
            
            case GDK_EXPOSE:
            case GDK_DAMAGE:
            {
                // Handled separately
                //fprintf(stderr, "GDK_EXPOSE (window %p)\n", t_event->expose.window);
                EnqueueEvent(gdk_event_copy(t_event));
                expose();
                break;
            }
                
            case GDK_FOCUS_CHANGE:
            {
                // OXT-Beyond: under labwc the keyboard goes to a palette and back to raise
                // it: no script hears of that (lnxmisc.cpp)
                if (dispatch &&
                    MCLinuxFocusEventIsForRaise(t_event->focus_change.window, t_event->focus_change.in))
                {
                    if (t_event->focus_change.in)
                        MCLinuxSetPalettesOwner(MCdispatcher->findstackd(t_event->focus_change.window));
                    t_handled = true;
                    break;
                }

                // Was focus gained or lost?
                if (t_event->focus_change.in)
                {
                    // Focus was gained. If we do not currently have focus, we
                    // can now assume that we do.
                    if (!m_application_has_focus)
                    {
                        m_application_has_focus = true;
                        hidebackdrop(true);
                        if (MCdefaultstackptr)
                            MCdefaultstackptr->getcard()->message(MCM_resume);
                        
                        MCstacks->hidepalettes(false);
                    }
                    
                    if (dispatch)
                    {
                        if (t_event->focus_change.window != MCtracewindow)
                            MCdispatcher->wkfocus(t_event->focus_change.window);

                        // OXT-Beyond: under labwc the palettes follow the
                        // stack that was clicked (lnxmisc.cpp)
                        MCLinuxSetPalettesOwner(MCdispatcher->findstackd(t_event->focus_change.window));

                        // OXT-Beyond: the window manager put the keyboard in
                        // the backdrop (backdrop_focus_target says when):
                        // it goes on to the stack it belongs in. That stack
                        // is given the keyboard focus at once, as if the
                        // window manager had done it: a window manager may
                        // not hand the X focus on (Mutter and xfwm4 keep it
                        // in a backdrop that was clicked), and the keys the
                        // backdrop then gets go to this stack (GDK_KEY_PRESS
                        // below), whose focused field must have them. When
                        // the window manager does hand it on, the stack's
                        // own focus event finds it focused already (kfocus).
                        if (backdrop != DNULL && t_event->focus_change.window == backdrop)
                        {
                            Window t_target = backdrop_focus_target();
                            if (t_target != nil)
                            {
                                setinputfocus(t_target);
                                if (t_target != MCtracewindow)
                                    MCdispatcher->wkfocus(t_target);
                            }
                        }
                    }
                    else
                        t_queue = true;
                }
                else
                {
                    // Focus was lost. Was it to another LiveCode window or to
                    // a different application?
                    bool t_lostfocus = false;
                    x11::Window t_return_window;
                    int t_return_revert_window;
                    
                    if (m_application_has_focus)
                    {
                        // GDK doesn't let us get the focus window so we have
                        // to use Xlib to get it. Sigh.
                        x11::XGetInputFocus(x11::gdk_x11_display_get_xdisplay(dpy), &t_return_window, &t_return_revert_window);
                        
                        // Look up the X11 window XID in GDK's window table. If
                        // it isn't found, it definitely isn't one of ours.
                        GdkWindow *t_window;
                        if ((t_window = x11::gdk_x11_window_lookup_for_display(dpy, t_return_window)) == NULL &&
                            !focus_window_is_ours(dpy, t_return_window))
                            t_lostfocus = true;
                        
                        // Even if we found it, it may not be ours. This is very
                        // unlikely but could happen if we've created a GdkWindow
                        // for it in the past (e.g. in import snapshot)
                        if ((backdrop != NULL && t_window == backdrop) || MCdispatcher->findstackd(t_window) != NULL)
                            t_lostfocus = false;
                        
                        if (t_lostfocus)
                        {
                            // Another application gained focus
                            m_application_has_focus = false;
                            hidebackdrop(true);
                            if (MCdefaultstackptr)
                                MCdefaultstackptr->getcard()->message(MCM_suspend);
                            
                            MCstacks->hidepalettes(true);
                        }
                    }
                    
                    if (dispatch)
                    {
                        if (t_event->focus_change.window != MCtracewindow)
                            MCdispatcher->wkunfocus(t_event->focus_change.window);
                    }
                    else
                        t_queue = true;
                }
                
                t_handled = true;
                break;
            }
                
            case GDK_KEY_PRESS:
            case GDK_KEY_RELEASE:
            {
                // We also want the key symbol for non-character keys etc
                uint32_t t_keysym = translatekeysym(t_event->key.keyval, t_event->key.hardware_keycode);
                
                // Update the current modifier state
                setmods(t_event->key.state, t_keysym, 0, False);
                
                // Check for the interrupt command
                if (t_event->type == GDK_KEY_PRESS && MCmodifierstate & MS_CONTROL)
                {
                    if (t_keysym == XK_Break || t_keysym == '.')
                    {
                        if (MCallowinterrupts && !MCdefaultstackptr->cantabort())
                            abort = True;
                        else
                            MCinterrupt = true;
                    }
                }
                
                if (dispatch)
                {
                    if (t_event->key.window != MCtracewindow)
                    {
                        // Let the IME have the key event first
                        bool t_ignore = false;
                        if (dispatch && MCactivefield && m_im_context != nil)
                        {
                            t_ignore = gtk_im_context_filter_keypress(m_im_context, &t_event->key);
                        }
                        
                        // No further processing of the event if the IME ate it
                        if (t_ignore)
                        {
                            t_handled = true;
                            break;
                        }
                        
                        // Convert the key event into a Unicode character
                        codepoint_t t_codepoint = gdk_keyval_to_unicode(t_event->key.keyval);
                        MCAutoStringRef t_text;
                        if (t_codepoint != 0)
                            /* UNCHECKED */ MCStringCreateWithBytes((byte_t*)&t_codepoint, sizeof(t_codepoint), kMCStringEncodingUTF32, false, &t_text);
                        else
                            t_text = MCValueRetain(kMCEmptyString);
                        
                        // OXT-Beyond: a key the backdrop got (the window
                        // manager left the keyboard in it, or took no focus
                        // given back) goes to the stack the keyboard belongs
                        // in, as on macOS, where the backdrop never has the
                        // keys; it was lost.
                        Window t_key_window = t_event->key.window;
                        if (backdrop != DNULL && t_key_window == backdrop)
                        {
                            Window t_target = backdrop_focus_target();
                            if (t_target != nil)
                                t_key_window = t_target;
                        }

                        MCeventtime = t_event->key.time;
                        if (t_event->type == GDK_KEY_PRESS)
                            MCdispatcher->wkdown(t_key_window, *t_text, t_keysym);
                        else
                            MCdispatcher->wkup(t_key_window, *t_text, t_keysym);
                    }
                }
                else
                {
                    t_queue = true;
                }
                
                t_handled = true;
                break;
            }
                
            case GDK_ENTER_NOTIFY:
            case GDK_LEAVE_NOTIFY:
            {
                if (t_event->type == GDK_ENTER_NOTIFY)
                {
                    // Update which stack currently contains the mouse
                    MCmousestackptr = MCdispatcher->findstackd(t_event->crossing.window);
                    if (MCmousestackptr)
                        MCmousestackptr->resetcursor(True);
                }
                else
                {
                    // The mouse is not within any of our stacks
                    MCmousestackptr = nil;
                }
                if (dispatch)
                {
                    if (t_event->crossing.window != MCtracewindow)
                    {
                        if (t_event->type == GDK_ENTER_NOTIFY)
                        {
                            if (MCmousestackptr)
                            {
                                // Send a window focus event
                                MCdispatcher->enter(t_event->crossing.window);
                                // OXT-Beyond: [[ HiDPI ]] in logical coords
                                MCPoint t_crossing_loc;
                                t_crossing_loc = screentologicalpoint(MCPointMake(t_event->crossing.x, t_event->crossing.y));
                                MCdispatcher->wmfocus(t_event->crossing.window, t_crossing_loc.x, t_crossing_loc.y);
                            }
                        }
                        else
                        {
                            // Send a window unfocus event
                            MCdispatcher->wmunfocus(t_event->crossing.window);
                        }
                    }
                }
                else
                {
                    t_queue = true;
                }
                
                t_handled = true;
                break;
            }
                
            case GDK_MOTION_NOTIFY:
            {
                // Get the most up-to-date motion event
                GdkEvent *t_new_event;
                while (GetFilteredEvent(&motion_event_filter_fn, t_new_event, NULL))
                {
                    gdk_event_free(t_event);
                    t_event = t_new_event;
                }
                
                // Update the modifier keys flags
                setmods(t_event->motion.state, 0, 0, False);
                
                // IM-2013-08-12: [[ ResIndependence ]] Scale mouse coords to user space
                // OXT-Beyond: [[ HiDPI ]] and from the screen's pixels to logical coords
                MCGFloat t_scale;
                t_scale = MCResGetPixelScale() * MCLinuxGetLogicalToScreenScale();
                
                MCPoint t_mouseloc;
                t_mouseloc = MCPointMake(t_event->motion.x / t_scale, t_event->motion.y / t_scale);
                
                MCStack *t_mousestack;
                t_mousestack = MCdispatcher->findstackd(t_event->motion.window);
                
                // In certain types of modal loops (e.g. drag-and-drop) we may
                // be receiving events from other windows - in that case, the
                // window won't be found and some massaging is required
                if (t_mousestack == NULL && MCmousestackptr)
                {
                    // Retain the current mouse stack and adjust the coordinates
                    // to be relative to it
                    t_mousestack = MCmousestackptr;
                    gint ox, oy;
                    gdk_window_get_origin(MCmousestackptr->getwindow(), &ox, &oy);
                    t_mouseloc = MCPointMake((t_event->motion.x_root - ox) / t_scale, (t_event->motion.y_root - oy) / t_scale);
                }
                
                // IM-2013-10-09: [[ FullscreenMode ]] Update mouseloc with MCscreen getters & setters
                MCscreen->setmouseloc(t_mousestack, t_mouseloc);
                
                // If this is a motion hint event, request the rest
                if (t_event->motion.is_hint)
                    gdk_event_request_motions(&t_event->motion);
                
                // Detect if we should start a drag
                if (!dragclick && (MCU_abs(MCmousex - MCclicklocx) > 4 || MCU_abs(MCmousey - MCclicklocy) > 4) && MCbuttonstate != 0)
                {
                    last_window = t_event->motion.window;
                    dragclick = true;
                    MCdispatcher->wmdrag(last_window);
                }
                
                if (dispatch)
                {
                    if (t_event->motion.window != MCtracewindow)
                    {
                        MCeventtime = t_event->motion.time;
                        MCdispatcher->wmfocus(t_event->motion.window, t_mouseloc.x, t_mouseloc.y);
                    }
                }
                else
                    t_queue = true;
                
                t_handled = true;
                break;
            }
             
            case GDK_SCROLL:
            case GDK_BUTTON_PRESS:
            {
                // We're not dragging
                dragclick = false;
                
                // Update the mouse button status
                if (t_event->type == GDK_BUTTON_PRESS)
                    setmods(t_event->button.state, 0, t_event->button.button, False);
                else
                    setmods(t_event->scroll.state, 0, 0, False);
                
                // IM-2013-08-12: [[ ResIndependence ]] Scale mouse coords to user space
                // OXT-Beyond: [[ HiDPI ]] and from the screen's pixels to logical coords
                MCGFloat t_scale;
                t_scale = MCResGetPixelScale() * MCLinuxGetLogicalToScreenScale();
                
                // NOTE: this depends on the offsets for the x and y positions
                // of the event being in the same place in the GdkEventButton
                // and GdkEventScroll structures.
                MCPoint t_clickloc;
                t_clickloc = MCPointMake(t_event->button.x / t_scale, t_event->button.y / t_scale);
                
                MCStack *t_mousestack;
                t_mousestack = MCdispatcher->findstackd(t_event->motion.window);
                
                // IM-2013-10-09: [[ FullscreenMode ]] Update mouseloc with MCscreen getters & setters
                // FG-2014-09-22: [[ Bugfix 13225 ]] Update the mouse position before the click
                MCscreen->setmouseloc(t_mousestack, t_clickloc);
                
                MCStack *t_old_clickstack;
                MCPoint  t_old_clickloc;
                MCscreen->getclickloc(t_old_clickstack, t_old_clickloc);
                
                // IM-2013-10-09: [[ FullscreenMode ]] Update clicklock with MCscreen getters & setters
                MCscreen->setclickloc(MCmousestackptr, t_clickloc);
                
                // Used for measuring double clicks
                static guint32 clicktime = -1;
                
                if (dispatch)
                {
                    if (t_event->button.window != MCtracewindow)
                    {
                        MCeventtime = t_event->button.time;
                        
                        // Is this a mouse scroll event?
                        if (MCmousestackptr && t_event->type == GDK_SCROLL)
                        {
                            // Find the object that should receive the scroll
                            MCObject *mfocused = MCmousestackptr->getcard()->getmfocused();
                            if (mfocused == NULL)
                                mfocused = MCmousestackptr->getcard();
                            
                            if (mfocused != NULL)
                            {
                                switch (t_event->scroll.direction)
                                {
                                    // GDK events are named for the 'natural scrolling' version and interpreted according to system settings
                                    case GDK_SCROLL_UP:
                                        mfocused->kdown(kMCEmptyString, XK_WheelDown);
                                        break;
                                        
                                    case GDK_SCROLL_DOWN:
                                        mfocused->kdown(kMCEmptyString, XK_WheelUp);
                                        break;
                                        
                                    case GDK_SCROLL_LEFT:
                                        mfocused->kdown(kMCEmptyString, XK_WheelRight);
                                        break;
                                        
                                    case GDK_SCROLL_RIGHT:
                                        mfocused->kdown(kMCEmptyString, XK_WheelLeft);
                                        break;
                                }
                            }
                        }
                        else
                        {
                            // Not a scroll, actually a button press
                            uint16_t t_delay;
                            
                            if (t_event->button.time < clicktime) /* 32-bit wrap */
                                t_delay = (t_event->button.time + 10000) - (clicktime + 10000);
                            else
                                t_delay = t_event->button.time - clicktime;
                            
                            clicktime = t_event->button.time;
                            
                            // A click into a stack while the keyboard focus is
                            // in a window a native layer embeds in a stack (the
                            // browser widget's CEF window, which takes the focus
                            // when it is clicked) gives the focus back to the
                            // clicked stack. The window manager does not: to it
                            // the stack's window is still the active window, so
                            // the keys went on to the browser.
                            if (t_mousestack != NULL && t_mousestack->getwindow() != NULL)
                            {
                                x11::Display *t_xdisplay = x11::gdk_x11_display_get_xdisplay(dpy);
                                x11::Window t_focus_window;
                                int t_focus_revert;
                                x11::XGetInputFocus(t_xdisplay, &t_focus_window, &t_focus_revert);
                                if (x11::gdk_x11_window_lookup_for_display(dpy, t_focus_window) == NULL &&
                                    focus_window_is_ours(dpy, t_focus_window))
                                {
                                    gdk_error_trap_push();
                                    x11::XSetInputFocus(t_xdisplay, x11::gdk_x11_drawable_get_xid(t_mousestack->getwindow()), RevertToParent, t_event->button.time);
                                    gdk_flush();
                                    gdk_error_trap_pop();
                                }
                            }
                            
                            // Was the click on the background window?
                            if (backdrop != DNULL && t_event->button.window == backdrop)
                                MCdefaultstackptr->getcard()->message_with_args(MCM_mouse_down_in_backdrop, t_event->button.button);
                            else
                            {
                                // MM-2013-09-16: [[ Bugfix 11176 ]] Make sure we calculate the y delta correctly.
                                if (t_delay < MCdoubletime
                                    && MCU_abs(t_old_clickloc.x - t_clickloc.x) < MCdoubledelta
                                    && MCU_abs(t_old_clickloc.y - t_clickloc.y) < MCdoubledelta)
                                {
                                    // If we've already detected a double-click,
                                    // this must be a treble-click event.
                                    if (doubleclick)
                                    {
                                        doubleclick = False;
                                        tripleclick = True;
                                        MCdispatcher->wmdown(t_event->button.window, t_event->button.button);
                                    }
                                    else
                                    {
                                        // This is a double-click event
                                        doubleclick = True;
                                        MCdispatcher->wdoubledown(t_event->button.window, t_event->button.button);
                                    }
                                    
                                    reset = True;
                                }
                                else
                                {
                                    doubleclick = tripleclick = false;
                                    MCdispatcher->wmfocus(t_event->button.window, t_clickloc.x, t_clickloc.y);
                                    MCdispatcher->wmdown(t_event->button.window, t_event->button.button);
                                }
                            }
                        }
                    }
                }
                else
                {
                    t_queue = true;
                }
                
                t_handled = true;
                break;
            }
                
            case GDK_BUTTON_RELEASE:
            {
                // No longer in a drag-and-drop situation
                dragclick = false;
                
                // Update the current button state
                setmods(t_event->button.state, 0, t_event->button.button, True);
                
                if (dispatch)
                {
                    if (backdrop != DNULL && t_event->button.window == backdrop)
                    {
                        // Don't send mouse events to the backdrop
                        MCdefaultstackptr->getcard()->message_with_args(MCM_mouse_up_in_backdrop, t_event->button.button);
                    }
                    else
                    {
                        if (t_event->button.window != MCtracewindow)
                        {
                            MCeventtime = t_event->button.time;
                            if (doubleclick)
                                MCdispatcher->wdoubleup(t_event->button.window, t_event->button.button);
                            else
                                MCdispatcher->wmup(t_event->button.window, t_event->button.button);
                            reset = True;
                        }
                    }
                }
                else
                {
                    t_queue = true;
                }
                
                t_handled = true;
                break;
            }
                
            // This replaces the need to check for state changes in the property
            // notify handler.
            case GDK_WINDOW_STATE:
            {
                // Which window underwent a state change?
                MCeventtime = gdk_event_get_time(t_event);
                MCStack *t_target = MCdispatcher->findstackd(t_event->window_state.window);
                if (t_target != NULL)
                {
                    // Which state flags changed?
                    if (t_event->window_state.changed_mask & GDK_WINDOW_STATE_ICONIFIED)
                    {
                        // Was the iconified flag set or cleared?
                        if (t_event->window_state.new_window_state & GDK_WINDOW_STATE_ICONIFIED)
                            t_target->iconify();
                        else
                            t_target->uniconify();
                    }
                }
                
                t_handled = true;
                break;
            }
                
            case GDK_PROPERTY_NOTIFY:
                // No longer required - only monitored for window state changes
                // which GDK provides more explicit events for.
                break;
                
            case GDK_CONFIGURE:
            {
                // Window geometry has changed
                // We may need to handle window geometry limits ourselves
                MCStack *t_stack = MCdispatcher->findstackd(t_event->configure.window);
                if (t_stack == nil)
                    break;

                // OXT-Beyond: only a resizable stack is held to its minimum
                // and maximum size here. A stack that is not resizable asks
                // the window manager for exactly its own size (setsizehints
                // makes the minimum and the maximum both that size), and a
                // script may have made that size larger than its maxHeight or
                // smaller than its minWidth, as the Property Inspector's
                // effect popup does (its height is the maxHeight the
                // inspector gave its rows, plus the OK button). Asking for
                // the clamped size then never ended: the window manager kept
                // the size its hints allowed and answered every request
                // with another configure event, so the engine sent
                // unmaximize and resize requests in a tight loop, a core of
                // CPU busy and the window manager's state for that window
                // rewritten thousands of times a second, for as long as the
                // window was open. The window keeps the size the stack has.
                if (!t_stack->getflag(F_RESIZABLE))
                {
                    MCdispatcher->wreshape(t_event->configure.window);
                    break;
                }

                GdkGeometry t_geom;
                gint t_new_width, t_new_height;
                guint t_flags = GDK_HINT_MIN_SIZE|GDK_HINT_MAX_SIZE;
 
                t_geom.min_width = t_stack->getminwidth();
                t_geom.max_width = t_stack->getmaxwidth();
                t_geom.min_height = t_stack->getminheight();
                t_geom.max_height = t_stack->getmaxheight();
                
                // OXT-Beyond: [[ HiDPI ]] The limits are in logical coords, the
                // event's size in the screen's pixels.
                MCGFloat t_scale;
                t_scale = MCLinuxGetLogicalToScreenScale();
                if (t_scale != 1.0)
                {
                    MCRectangle t_minrect, t_maxrect;
                    t_minrect = logicaltoscreenrect(MCRectangleMake(0, 0, t_stack->getminwidth(), t_stack->getminheight()));
                    t_maxrect = logicaltoscreenrect(MCRectangleMake(0, 0, t_stack->getmaxwidth(), t_stack->getmaxheight()));
                    t_geom.min_width = t_minrect.width;
                    t_geom.min_height = t_minrect.height;
                    t_geom.max_width = t_maxrect.width;
                    t_geom.max_height = t_maxrect.height;
                }
                
                gdk_window_constrain_size(&t_geom, GdkWindowHints(t_flags),
                                         t_event->configure.width, t_event->configure.height,
                                         &t_new_width, &t_new_height);
                
                if (t_new_width != t_event->configure.width || t_new_height != t_event->configure.height)
                {
                    gdk_window_unmaximize(t_event->configure.window);
                    gdk_window_resize(t_event->configure.window, t_new_width, t_new_height);
                }                        
                
                MCdispatcher->wreshape(t_event->configure.window);
                break;
            }
                
#ifndef _LINUX_GTK3
            case GDK_CLIENT_EVENT:
                // Hmm - do we still need to react to any of these?
                break;
#endif
                
            case GDK_SELECTION_CLEAR:
            {
                // Tell the appropriate clipboard that it lost ownership
                MCLinuxRawClipboard* t_clipboard = NULL;
                if (t_event->selection.selection == GDK_SELECTION_PRIMARY)
                    t_clipboard = static_cast<MCLinuxRawClipboard*> (MCselection->GetRawClipboard());
                else if (t_event->selection.selection == GDK_SELECTION_CLIPBOARD)
                    t_clipboard = static_cast<MCLinuxRawClipboard*> (MCclipboard->GetRawClipboard());
                else if (t_event->selection.selection == MCdndselectionatom)
                    t_clipboard = static_cast<MCLinuxRawClipboard*> (MCdragboard->GetRawClipboard());
                if (t_clipboard)
                    t_clipboard->LostSelection();
                
                if (t_event->selection.time != MCeventtime)
                {
                    // Clear the active selection
                    if (MCactivefield)
                        MCactivefield->unselect(False, False);
                }
                
                break;
            }
                
            case GDK_SELECTION_NOTIFY:
                // Handled as a drag-and-drop event
                DnDClientEvent(t_event);
                break;
                
            case GDK_SELECTION_REQUEST:
                HandleSelectionRequest(t_event);
                break;
            
            case GDK_DRAG_ENTER:
            case GDK_DRAG_LEAVE:   
            case GDK_DRAG_MOTION:  
            case GDK_DRAG_STATUS:
            case GDK_DROP_START:
            case GDK_DROP_FINISHED:
                DnDClientEvent(t_event);
                break;

            default:
                // Any other event types are ignored
                break;
        }
        
        // Flush all pending messages to X11
        gdk_display_flush(dpy);
        
        // Queue the message if required. Otherwise, dispose of it
        if (t_queue)
        {
            EnqueueEvent(t_event);
            t_event = NULL;
        }
        else if (t_event != NULL)
        {
            gdk_event_free(t_event);
            t_event = NULL;
        }
    }
    
    return t_handled;
}

// Puts the data of p_clipboard's selection in the form p_target into
// p_property of p_requestor, as a conversion request for that target asks.
// Returns false, having set nothing, if the selection has no such form.
static bool ConvertSelectionTarget(MCLinuxRawClipboard *p_clipboard,
                                   GdkWindow *p_requestor,
                                   GdkAtom p_target,
                                   GdkAtom p_property)
{
    static GdkAtom s_targets = gdk_atom_intern_static_string("TARGETS");
    if (p_target == s_targets)
    {
        // Get the list of types we can convert to
        MCAutoDataRef t_targets(p_clipboard->CopyTargets());
        if (*t_targets == NULL)
            return false;
        
        // Set a property on the requestor containing the list of targets we
        // can convert to.
        uindex_t t_atom_count = MCDataGetLength(*t_targets)/sizeof(gulong);
        gdk_property_change(p_requestor, p_property,
                            GDK_SELECTION_TYPE_ATOM,
                            32,
                            GDK_PROP_MODE_REPLACE,
                            (const guchar*)MCDataGetBytePtr(*t_targets),
                            t_atom_count);
        return true;
    }
    
    // Turn the requested selection into a string
    MCAutoStringRef t_atom_string(MCLinuxRawClipboard::CopyTypeForAtom(p_target));
    
    // Get the requested representation of the data
    const MCRawClipboardItemRep* t_rep = NULL;
    MCAutoRefcounted<const MCLinuxRawClipboardItem> t_item = p_clipboard->GetSelectionItem();
    if (t_item != NULL)
        t_rep = t_item->FetchRepresentationByType(*t_atom_string);
    
    // Get the data in the requested form
    MCAutoDataRef t_data;
    if (t_rep != NULL)
        t_data.Give(t_rep->CopyData());
    if (*t_data == NULL)
        return false;
    
    // Transfer the data to the requestor via the property that it specified
    gdk_property_change(p_requestor, p_property,
                        p_target,
                        8,
                        GDK_PROP_MODE_REPLACE,
                        (const guchar*)MCDataGetBytePtr(*t_data),
                        MCDataGetLength(*t_data));
    return true;
}

GdkWindow *MCLinuxCopySelectionRequestor(GdkDisplay *p_display, GdkEvent *p_event)
{
#ifdef _LINUX_GTK3
    if (p_event->selection.requestor == NULL)
        return NULL;
    return (GdkWindow*)g_object_ref(p_event->selection.requestor);
#else
    return x11::gdk_x11_window_foreign_new_for_display(p_display, p_event->selection.requestor);
#endif
}

void MCLinuxAnswerSelectionRequest(GdkDisplay *p_display, GdkEvent *p_event, GdkAtom p_property)
{
    // The answer has to go out on the connection that the data went out on:
    // that of the window from MCLinuxCopySelectionRequestor, where
    // gdk_property_change put it. The engine has two connections, and on the
    // other one the answer could overtake the data, and the requestor then
    // found nothing to read. With GTK 2 that window is p_display's, and
    // gdk_selection_send_notify would use GDK's default display. GDK 3 makes
    // the window for the connection that the request came on, which for the
    // clipboard is that of GDK's default display.
#ifdef _LINUX_GTK3
    p_display = gdk_window_get_display(p_event->selection.requestor);
#endif
    gdk_selection_send_notify_for_display(p_display,
                                          p_event->selection.requestor,
                                          p_event->selection.selection,
                                          p_event->selection.target,
                                          p_property,
                                          p_event->selection.time);
    
    // (our callers flush only the engine's own connection)
    gdk_display_flush(p_display);
}

void MCScreenDC::HandleSelectionRequest(GdkEvent *p_event)
{
    // Get the clipboard associated with the requested selection
    // Checking for ownership is unreliable in GDK so don't bother
    // -- we just fulfil the request anyway.
    MCLinuxRawClipboard* t_clipboard;
    if (p_event->selection.selection == GDK_SELECTION_PRIMARY)
        t_clipboard = static_cast<MCLinuxRawClipboard*> (MCselection->GetRawClipboard());
    else if (p_event->selection.selection == GDK_SELECTION_CLIPBOARD)
        t_clipboard = static_cast<MCLinuxRawClipboard*> (MCclipboard->GetRawClipboard());
    else if (p_event->selection.selection == MCdndselectionatom)
        t_clipboard = static_cast<MCLinuxRawClipboard*> (MCdragboard->GetRawClipboard());
    else
        t_clipboard = NULL;
    
    // Note: we don't use a secondary selection
    if (t_clipboard == NULL)
        return;
    
    // Convert the requestor window XID into a GdkWindow
    GdkWindow *t_requestor;
    t_requestor = MCLinuxCopySelectionRequestor(dpy, p_event);
    if (t_requestor == NULL)
        return;
    
    // There is a backwards-compatibility issue with the way the
    // ICCCM deals with selections: older clients can request a
    // selection but not supply a property name. In that case,
    // the property set should be equal to the target name.
    //
    // The GDK manual does not say whether it works around this
    // wrinkle so we might as well check ourselves.
    GdkAtom t_property;
    if (p_event->selection.property != GDK_NONE)
        t_property = p_event->selection.property;
    else
        t_property = p_event->selection.target;
    
    // What type should the selection be converted to?
    static GdkAtom s_multiple = gdk_atom_intern_static_string("MULTIPLE");
    static GdkAtom s_timestamp = gdk_atom_intern_static_string("TIMESTAMP");
    static GdkAtom s_atom_pair = gdk_atom_intern_static_string("ATOM_PAIR");
    bool t_converted = false;
    if (p_event->selection.target == s_multiple)
    {
        // MULTIPLE (ICCCM 2.6.2): the property holds pairs of a target and
        // the property to put it in. Each one is converted; one that can't
        // be has its property replaced by None, and the pairs are written
        // back. The clipboard managers that keep the clipboard when an
        // application quits (those of GNOME and Xfce among them) read it
        // this way, and GDK leaves MULTIPLE to the application (GTK answers
        // it; this engine uses GDK alone). A requestor that names no
        // property is refused, as ICCCM requires one for MULTIPLE.
        GdkAtom t_type = GDK_NONE;
        gint t_format = 0;
        gint t_length = 0;
        guchar *t_pairs = NULL;
        if (p_event->selection.property != GDK_NONE &&
            gdk_property_get(t_requestor, t_property, s_atom_pair,
                             0, 0x1FFFFFFF, FALSE,
                             &t_type, &t_format, &t_length, &t_pairs) &&
            t_pairs != NULL && t_type == s_atom_pair && t_format == 32)
        {
            // GDK hands ATOM_PAIR data over as an array of GdkAtoms, and
            // t_length counts its bytes
            GdkAtom *t_atoms = reinterpret_cast<GdkAtom *>(t_pairs);
            gint t_count = t_length / gint(sizeof(GdkAtom));
            for (gint i = 0; i + 1 < t_count; i += 2)
            {
                if (t_atoms[i + 1] == GDK_NONE ||
                    t_atoms[i] == s_multiple ||
                    !ConvertSelectionTarget(t_clipboard, t_requestor,
                                            t_atoms[i], t_atoms[i + 1]))
                    t_atoms[i + 1] = GDK_NONE;
            }
            gdk_property_change(t_requestor, t_property,
                                s_atom_pair,
                                32,
                                GDK_PROP_MODE_REPLACE,
                                t_pairs,
                                t_count);
            t_converted = true;
        }
        if (t_pairs != NULL)
            g_free(t_pairs);
    }
    else if (p_event->selection.target == s_timestamp)
    {
        // This should be handled by GDK
        MCAssert(false);
        t_converted = false;
    }
    else
    {
        t_converted = ConvertSelectionTarget(t_clipboard, t_requestor,
                                             p_event->selection.target,
                                             t_property);
    }
    
    // Notify the requestor that we have replied or, if the data could not
    // be converted to the format that was requested, reject the request.
    MCLinuxAnswerSelectionRequest(dpy, p_event, t_converted ? t_property : GDK_NONE);
    
    // We don't need the requestor window handle any longer
    g_object_unref(t_requestor);
}

void MCScreenDC::waitmessage(GdkWindow* w, int event_type)
{
	// Does nothing
}


GdkAtom MCworkareaatom;
GdkAtom MCstrutpartialatom;
GdkAtom MCclientlistatom;
GdkAtom MCdndselectionatom;


void MCScreenDC::EnqueueGdkEvents(bool p_block)
{
    MCLinuxTermHold t_hold;

    while (true)
    {
        // Run the GLib main loop. We only block for the first iteration.
        //gdk_threads_leave();
        while (g_main_context_iteration(NULL, p_block))
            p_block = false;
        //gdk_threads_enter();
        
        // Enqueue any further GDK events
        GdkEvent *t_event = gdk_event_get();
        if (t_event == NULL)
            break;
        
        // GTK hasn't had a chance at this event yet
        //gtk_main_do_event(t_event);
        
        EnqueueEvent(t_event);
    }
}

bool MCScreenDC::GetFilteredEvent(bool (*p_filterfn)(GdkEvent*, void*), GdkEvent* &r_event, void *p_context, bool p_may_block)
{
    // Gather all events into the pending events queue. Because we are looking
    // for a particular event, we can allow blocking until it arrives if the
    // caller desires it.
    //
    // OXT-Beyond: only when it is not there yet. It may have come together with
    // the one that the caller got last, and waiting for more then lasted until
    // something else happened.
    EnqueueGdkEvents(false);
    if (TakeFilteredEvent(p_filterfn, r_event, p_context))
        return true;
    if (!p_may_block)
        return false;
    
    EnqueueGdkEvents(true);
    return TakeFilteredEvent(p_filterfn, r_event, p_context);
}

bool MCScreenDC::TakeFilteredEvent(bool (*p_filterfn)(GdkEvent*, void*), GdkEvent* &r_event, void *p_context)
{
    MCEventnode *t_eventnode = pendingevents;
    while (t_eventnode != NULL)
    {
        if (p_filterfn(t_eventnode->event, p_context))
        {
            r_event = gdk_event_copy(t_eventnode->event);
            t_eventnode = t_eventnode->remove(pendingevents);
            delete t_eventnode;
            return true;
        }
        
        // Remember that the list is circular
        if (t_eventnode->next() == pendingevents)
            t_eventnode = NULL;
        else
            t_eventnode = t_eventnode->next();
    }
    
    return false;
}

// Whether the event is the key press that stops a script: Control-period or
// Control-Break, as on Windows (w32dce.cpp) and as the dictionary's
// allowInterrupts says. (OXT-Beyond: Control applied to Break only, so a period
// alone stopped the running handler: one typed while it ran, or into a GTK file
// dialog it had opened (gdk_event_fn queues the dialog's keys here too), once
// the dialog had returned.)
static bool is_abort_key(const GdkEvent *p_event)
{
    return p_event->type == GDK_KEY_PRESS &&
           (p_event->key.state & GDK_CONTROL_MASK) != 0 &&
           (p_event->key.keyval == XK_Break || p_event->key.keyval == 0x2e /*XK_period*/);
}

void MCScreenDC::EnqueueEvent(GdkEvent* p_event)
{
    if (is_abort_key(p_event))
        m_has_abort_key = true;

    MCEventnode *t_node = new (nothrow) MCEventnode(p_event);
    t_node->appendto(pendingevents);
}

// Whether the running script is to be stopped, as one of the events that have come
// since this was last asked says. That event is gone then, with all the others of
// its kind: a key that is held down is pressed many times. A script that must not
// be stopped finds it in the interrupt, and the event stays where it is: it is a
// key like any other for the stack that has the keyboard, once the script has ended.
Boolean MCScreenDC::takeabortkey(void)
{
    // (there can be thousands of events, and this is asked very often)
    if (!m_has_abort_key)
        return False;
    m_has_abort_key = false;

    bool t_stops = MCallowinterrupts && MCdefaultstackptr && !MCdefaultstackptr->cantabort();
    bool t_found = false;
    MCEventnode *t_node = pendingevents;
    while (t_node != NULL)
    {
        MCEventnode *t_next = t_node->next();
        bool t_is_last = t_next == pendingevents;
        if (is_abort_key(t_node->event))
        {
            t_found = true;
            if (t_stops)
            {
                t_node->remove(pendingevents);
                delete t_node;
            }
        }
        t_node = t_is_last ? NULL : t_next;
    }

    // (a wait for messages can have dealt with it)
    if (!t_found)
        return False;

    if (!t_stops)
        MCinterrupt = True;
    return t_stops;
}

void MCScreenDC::IME_OnCommit(GtkIMContext*, gchar *p_utf8_string)
{
    MCAutoStringRef t_text;
    /* UNCHECKED */ MCStringCreateWithBytes((byte_t*)p_utf8_string, strlen(p_utf8_string), kMCStringEncodingUTF8, false, &t_text);
    
    if (MCStringGetLength(*t_text) == 1)
    {
        if (MCStringIsNative(*t_text))
            MCdispatcher->wkdown(MCactivefield->getstack()->getwindow(), *t_text, MCStringGetCodepointAtIndex(*t_text, 0));
        else
            MCdispatcher->wkdown(MCactivefield->getstack()->getwindow(), *t_text, MCStringGetCodepointAtIndex(*t_text, 0)|XK_Class_codepoint);
    }
    else
    {
        // Insert the text from the IME into the active field
        MCactivefield->stopcomposition(True, False);
        MCactivefield->finsertnew(FT_IMEINSERT, *t_text, LCH_UNICODE);
    }
}

bool MCScreenDC::IME_OnDeleteSurrounding(GtkIMContext*, gint p_offset, gint p_length)
{
    return false;
}

void MCScreenDC::IME_OnPreeditChanged(GtkIMContext* p_context)
{
    if (!MCactivefield)
        return;
    
    // Get the string. We ignore the attributes list entirely.
    gchar *t_utf8_string;
    gint t_cursor_pos;
    gtk_im_context_get_preedit_string(p_context, &t_utf8_string, NULL, &t_cursor_pos);
    
    MCAutoStringRef t_string;
    /* UNCHECKED */ MCStringCreateWithBytes((byte_t*)t_utf8_string, strlen(t_utf8_string), kMCStringEncodingUTF8, false, &t_string);
    g_free(t_utf8_string);
    
    // Do the insert
    MCactivefield->startcomposition();
    MCactivefield->finsertnew(FT_IMEINSERT, *t_string, LCH_UNICODE);
    
    // Update the cursor position
    MCactivefield->setcompositioncursoroffset(t_cursor_pos);
}

void MCScreenDC::IME_OnPreeditEnd(GtkIMContext*)
{
    if (!MCactivefield)
        return;
    
    MCactivefield->stopcomposition(True, False);
}

void MCScreenDC::IME_OnPreeditStart(GtkIMContext*)
{
    if (!MCactivefield)
        return;
    
    MCactivefield->startcomposition();
}

void MCScreenDC::IME_OnRetrieveSurrounding(GtkIMContext*)
{
    ;
}

void MCScreenDC::clearIME(Window w)
{
    if (!m_has_gtk)
        return;
    
    gtk_im_context_reset(m_im_context);
}

void MCScreenDC::activateIME(Boolean activate)
{
    if (!m_has_gtk)
        return;
    
    // SN-2015-04-22: [[ Bug 14994 ]] Ensure that there is an activeField
    //  before starting the IME in it.
    if (activate && MCactivefield)
    {
        gtk_im_context_set_client_window(m_im_context, MCactivefield->getstack()->getwindow());
        gtk_im_context_focus_in(m_im_context);
        
        if (MCinlineinput)
            gtk_im_context_set_use_preedit(m_im_context, TRUE);
        else
            gtk_im_context_set_use_preedit(m_im_context, FALSE);
    }
    else
    {
        gtk_im_context_focus_out(m_im_context);
    }
}

void MCScreenDC::configureIME(int32_t x, int32_t y)
{
    if (!m_has_gtk)
        return;
    
    // OXT-Beyond: [[ HiDPI ]] The caret is given in logical coords
    MCPoint t_loc;
    t_loc = logicaltoscreenpoint(MCPointMake(x, y));
    
    GdkRectangle t_cursor;
    t_cursor.x = t_loc.x;
    t_cursor.y = t_loc.y;
    t_cursor.width = t_cursor.height = 1;
    
    gtk_im_context_set_cursor_location(m_im_context, &t_cursor);
}

void init_xDnD()
{
    ;
}

void MCScreenDC::DnDClientEvent(GdkEvent* p_event)
{
    switch (p_event->type)
    {
        case GDK_EXPOSE:
        case GDK_DAMAGE:
        {
            // Handled separately
            //fprintf(stderr, "GDK_EXPOSE (window %p)\n", t_event->expose.window);
            EnqueueEvent(gdk_event_copy(p_event));
            expose();
            break;
        }
        
        case GDK_DRAG_ENTER:
        {
            //fprintf(stderr, "DND: drag enter\n");
            // Temporarily set the modifier state to the asynchronous state
            uint16_t t_old_modstate = MCmodifierstate;
            MCmodifierstate = MCscreen->querymods();
            
            // Ensure our dragboard ownership info is up-to-date
            MCLinuxRawClipboard* t_dragboard = static_cast<MCLinuxRawClipboard*>(MCdragboard->GetRawClipboard());
            if (!MCdispatcher->isdragsource())
               t_dragboard->LostSelection();
            t_dragboard->SetDragContext(p_event->dnd.context);
            
            // We use the destination window as the clipboard window for drag-
            // and-drop operations from outside LiveCode as some sources get
            // confused when the window requesting the data != the drag target
            // window.
            if (!MCdispatcher->isdragsource())
                t_dragboard->SetClipboardWindow(p_event->dnd.window);
            
            // Handle the event
            MCdispatcher->wmdragenter(p_event->dnd.window);
            
            // Also perform a motion so that we have some status to return. If
            // we don't do this, some drag sources will get confused.
            
            // Fall through to the GDK_DRAG_MOTION_CASE
        }
            
        case GDK_DRAG_MOTION:
        {
            //fprintf(stderr, "DND: drag motion\n");
            // Translate the position from root to relative coordinates
            uint32_t wx, wy;    // Window-relative coordinates
            gint ox, oy;        // Window origin in root coordinates
            gdk_window_get_origin(p_event->dnd.window, &ox, &oy);
            wx = p_event->dnd.x_root - ox;
            wy = p_event->dnd.y_root - oy;
            
            // OXT-Beyond: [[ HiDPI ]] in logical coords
            MCGFloat t_scale;
            t_scale = MCLinuxGetLogicalToScreenScale();
            if (t_scale != 1.0)
            {
                wx = uint32_t(int32_t(wx) / t_scale);
                wy = uint32_t(int32_t(wy) / t_scale);
            }
            
            // Temporarily adopt the asynchronous modifier state
            uint16_t t_old_modstate = MCmodifierstate;
            MCmodifierstate = MCscreen->querymods();
            
            // Handle the event
            MCDragActionSet t_action;
            t_action = MCdispatcher->wmdragmove(p_event->dnd.window, wx, wy);
            
            // Restore modifier state
            MCmodifierstate = t_old_modstate;
            
            // Convert the selected drag action to the corresponding GDK value
            GdkDragAction t_gdk_action = GdkDragAction(0);
            if (t_action == DRAG_ACTION_COPY)
                t_gdk_action = GDK_ACTION_COPY;
            else if (t_action == DRAG_ACTION_MOVE)
                t_gdk_action = GDK_ACTION_MOVE;
            else if (t_action == DRAG_ACTION_LINK)
                t_gdk_action = GDK_ACTION_LINK;
            
            // Reply to the motion event
            gdk_drag_status(p_event->dnd.context, t_gdk_action, GDK_CURRENT_TIME);
            break;
        }
            
        case GDK_DRAG_LEAVE:
        {
            //fprintf(stderr, "DND: drag leave\n");
            // The drag is no longer relevant to us
            MCdispatcher->wmdragleave(p_event->dnd.window);
            static_cast<MCLinuxRawClipboard*>(MCdragboard->GetRawClipboard())->SetDragContext(NULL);
            MCdragboard->FlushData();
            break;
        }
            
        case GDK_DRAG_STATUS:
            // Only sent while we are in a D&D loop so shouldn't happen
            break;
            
        case GDK_DROP_START:
        {
            //fprintf(stderr, "DND: drop start\n");
            // Temporarily adopt the asynchronous modifier state
            uint16_t t_old_modstate = MCmodifierstate;
            MCmodifierstate = MCscreen->querymods();
            
            // Something was dropped on us
            MCdispatcher->wmdragdrop(p_event->dnd.window);
            
            // Restore the modifier state
            MCmodifierstate = t_old_modstate;
            
            // Tell the source that we are now finished with it
            gdk_drop_finish(p_event->dnd.context, TRUE, p_event->dnd.time);
            break;
        }
            
        case GDK_DROP_FINISHED:
            // Only sent while we are in a D&D loop so shouldn't happen
            break;
    }
}
