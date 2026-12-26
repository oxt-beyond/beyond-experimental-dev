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

// What is done with the events of GDK: the keyboard, the mouse, the focus, and what a
// window manager does with a window

#include "lnxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "dispatch.h"
#include "stack.h"
#include "card.h"
#include "field.h"
#include "util.h"
#include "region.h"
#include "stacklst.h"
#include "debug.h"

#include "globals.h"
#include "inputstate.h"
#include "clipboard.h"
#include "engine-settings.h"
#include "interface-settings.h"

#include "lnxdc.h"
#include "lnx-window.h"

#include "resolution.h"

#include <gdk/gdkkeysyms.h>

Boolean tripleclick = False;
static Boolean dragclick;

extern void MCLinuxSetPalettesOwner(MCStack *p_owner);
extern bool MCLinuxFocusEventIsForRaise(GdkWindow *p_window, bool p_in);
extern bool MCLinuxDialogKeepKeyboard(GdkWindow *p_dialog);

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

// What GDK sends to a window of ours that a drag is over
static bool drag_event_filter_fn(GdkEvent *p_event, void*)
{
    return p_event->type == GDK_DRAG_ENTER ||
           p_event->type == GDK_DRAG_MOTION ||
           p_event->type == GDK_DRAG_LEAVE;
}

// Deals with what has come, one event after another, and with what comes meanwhile.
// Whether there was something that a wait for messages ends with
Boolean MCScreenDC::handle(Boolean& r_abort)
{
    r_abort = False;
    bool t_handled = false;
    while (true)
    {
        // Place all events onto the pending event queue
        EnqueueGdkEvents();
        if (pendingevents == NULL)
            break;
        
        // Get the next event from the queue. Note that GDK requires these to be
        // disposed of after handling
        GdkEvent *t_event = gdk_event_copy(pendingevents->event);
        MCEventnode *tptr = (MCEventnode *)pendingevents->remove(pendingevents);
        delete tptr;
        
        if (HandleEvent(t_event, r_abort))
            t_handled = true;
        
        // Flush all pending messages to X11
        gdk_display_flush(dpy);
        gdk_event_free(t_event);
    }
    
    return t_handled;
}

bool MCScreenDC::HandleEvent(GdkEvent *&x_event, Boolean& x_abort)
{
    switch (x_event->type)
    {
        case GDK_DELETE:
            MCdispatcher->wclose(x_event->any.window);
            return false;
        
        case GDK_EXPOSE:
        case GDK_DAMAGE:
            // Handled together with all others that have come
            EnqueueEvent(gdk_event_copy(x_event));
            expose();
            return false;
        
        case GDK_FOCUS_CHANGE:
            // OXT-Beyond: under labwc the keyboard goes to a palette and back to raise
            // it: no script hears of that (lnxmisc.cpp)
            if (MCLinuxFocusEventIsForRaise(x_event->focus_change.window, x_event->focus_change.in))
            {
                if (x_event->focus_change.in)
                    MCLinuxSetPalettesOwner(MCdispatcher->findstackd(x_event->focus_change.window));
            }
            else if (!x_event->focus_change.in &&
                     MCdispatcher->findstackd(x_event->focus_change.window) != NULL &&
                     MCLinuxDialogKeepKeyboard(x_event->focus_change.window))
            {
                // OXT-Beyond: a dialog of the IDE's docked menu bar gets the keyboard
                // back from there under GNOME (lnxmisc.cpp). It has not lost it as far
                // as scripts can tell: the text typed in its field so far would be
                // selected when it comes back
            }
            else if (x_event->focus_change.in)
                HandleFocusIn(x_event->focus_change);
            else
                HandleFocusOut(x_event->focus_change);
            return true;
        
        case GDK_KEY_PRESS:
        case GDK_KEY_RELEASE:
            HandleKey(x_event->key, x_abort);
            return true;
        
        case GDK_ENTER_NOTIFY:
        case GDK_LEAVE_NOTIFY:
            HandleCrossing(x_event->crossing);
            return true;
        
        case GDK_MOTION_NOTIFY:
            HandleMotion(x_event);
            return true;
        
        case GDK_SCROLL:
            HandleScroll(x_event->scroll);
            return true;
        
        case GDK_BUTTON_PRESS:
            HandleButtonPress(x_event->button);
            return true;
        
        case GDK_BUTTON_RELEASE:
            HandleButtonRelease(x_event->button);
            return true;
        
        case GDK_WINDOW_STATE:
            // This replaces the need to check for state changes in the property
            // notify handler.
            HandleWindowState(x_event->window_state);
            return true;
        
        case GDK_PROPERTY_NOTIFY:
        case GDK_DESTROY:
            // Not required for the engine's own windows: GDK has more
            // explicit events for the changes of their state
            HandleSelectionTransfer(x_event);
            return false;
        
        case GDK_CONFIGURE:
            HandleConfigure(x_event->configure);
            return false;
        
        case GDK_SELECTION_CLEAR:
            HandleSelectionClear(x_event->selection);
            return false;
        
        case GDK_SELECTION_REQUEST:
            HandleSelectionRequest(x_event);
            return false;
        
        case GDK_SELECTION_NOTIFY:
        case GDK_DRAG_ENTER:
        case GDK_DRAG_LEAVE:
        case GDK_DRAG_MOTION:
        case GDK_DRAG_STATUS:
        case GDK_DROP_START:
        case GDK_DROP_FINISHED:
            DnDClientEvent(x_event);
            return false;
        
        default:
            // Any other event types are ignored
            return false;
    }
}

////////////////////////////////////////////////////////////////////////////////

void MCScreenDC::HandleFocusIn(const GdkEventFocus& p_event)
{
    // If we do not currently have focus, we can now assume that we do.
    if (!m_application_has_focus)
    {
        m_application_has_focus = true;
        hidebackdrop(true);
        if (MCdefaultstackptr)
            MCdefaultstackptr->getcard()->message(MCM_resume);
        
        MCstacks->hidepalettes(false);
    }
    
    if (p_event.window != MCDebugger::GetWindow())
        MCdispatcher->wkfocus(p_event.window);
    
    // OXT-Beyond: under labwc the palettes follow the stack that was clicked
    // (lnxmisc.cpp)
    MCLinuxSetPalettesOwner(MCdispatcher->findstackd(p_event.window));
    
    // OXT-Beyond: the window manager put the keyboard in the backdrop
    // (backdrop_focus_target says when): it goes on to the stack it belongs in.
    // That stack is given the keyboard focus at once, as if the window manager
    // had done it: a window manager may not hand the X focus on (Mutter and
    // xfwm4 keep it in a backdrop that was clicked), and the keys the backdrop
    // then gets go to this stack (HandleKey), whose focused field must have
    // them. When the window manager does hand it on, the stack's own focus event
    // finds it focused already (kfocus).
    if (backdrop != DNULL && p_event.window == backdrop)
    {
        Window t_target = backdrop_focus_target();
        if (t_target != nil)
        {
            setinputfocus(t_target);
            if (t_target != MCDebugger::GetWindow())
                MCdispatcher->wkfocus(t_target);
        }
    }
}

void MCScreenDC::HandleFocusOut(const GdkEventFocus& p_event)
{
    // Was it to another window of ours or to a different application?
    if (m_application_has_focus)
    {
        // GDK doesn't let us get the focus window so we have to use Xlib to get it
        x11::Window t_focus_window;
        int t_focus_revert;
        x11::XGetInputFocus(x11::gdk_x11_display_get_xdisplay(dpy), &t_focus_window, &t_focus_revert);
        if (!focus_window_is_ours(dpy, t_focus_window))
        {
            // Another application gained focus
            m_application_has_focus = false;
            hidebackdrop(true);
            if (MCdefaultstackptr)
                MCdefaultstackptr->getcard()->message(MCM_suspend);
            
            MCstacks->hidepalettes(true);
        }
    }
    
    if (p_event.window != MCDebugger::GetWindow())
        MCdispatcher->wkunfocus(p_event.window);
}

////////////////////////////////////////////////////////////////////////////////

void MCScreenDC::HandleKey(GdkEventKey& p_event, Boolean& x_abort)
{
    // We also want the key symbol for non-character keys etc
    uint32_t t_keysym = translatekeysym(p_event.keyval, p_event.hardware_keycode);
    
    // Update the current modifier state
    setmods(p_event.state, t_keysym, 0, False);
    
    // Check for the interrupt command
    if (p_event.type == GDK_KEY_PRESS && MCInputGetModifiers() & MS_CONTROL)
    {
        if (t_keysym == XK_Break || t_keysym == '.')
        {
            if (MCEngineInterruptScript())
                x_abort = True;
        }
    }
    
    if (p_event.window == MCDebugger::GetWindow())
        return;
    
    // Let the IME have the key event first. No further processing of the event if
    // the IME ate it
    if (MCField::getactive() != nil && m_im_context != nil && gtk_im_context_filter_keypress(m_im_context, &p_event))
        return;
    
    // Convert the key event into a Unicode character
    codepoint_t t_codepoint = gdk_keyval_to_unicode(p_event.keyval);
    // (GDK 3 has one for Tab, Return, Escape and the like too: as with GDK 2, none)
    if (t_codepoint < 0x20 || t_codepoint == 0x7F)
        t_codepoint = 0;
    MCAutoStringRef t_text;
    if (t_codepoint != 0)
        /* UNCHECKED */ MCStringCreateWithBytes((byte_t*)&t_codepoint, sizeof(t_codepoint), kMCStringEncodingUTF32, false, &t_text);
    else
        t_text = MCValueRetain(kMCEmptyString);
    
    // OXT-Beyond: a key the backdrop got (the window manager left the keyboard in
    // it, or took no focus given back) goes to the stack the keyboard belongs in, as
    // on macOS, where the backdrop never has the keys; it was lost.
    Window t_window = p_event.window;
    if (backdrop != DNULL && t_window == backdrop)
    {
        Window t_target = backdrop_focus_target();
        if (t_target != nil)
            t_window = t_target;
    }
    
    MCInputSetEventTime(p_event.time);
    if (p_event.type == GDK_KEY_PRESS)
        MCdispatcher->wkdown(t_window, *t_text, t_keysym);
    else
        MCdispatcher->wkup(t_window, *t_text, t_keysym);
}

////////////////////////////////////////////////////////////////////////////////

void MCScreenDC::HandleCrossing(const GdkEventCrossing& p_event)
{
    if (p_event.type == GDK_LEAVE_NOTIFY)
    {
        // The mouse is not within any of our stacks
        MCInputSetMouseStack(nil);
        if (p_event.window != MCDebugger::GetWindow())
            MCdispatcher->wmunfocus(p_event.window);
        return;
    }
    
    // Update which stack currently contains the mouse
    MCInputSetMouseStack(MCdispatcher->findstackd(p_event.window));
    if (MCInputGetMouseStack() == nil)
        return;
    
    MCInputGetMouseStack()->resetcursor(True);
    if (p_event.window == MCDebugger::GetWindow())
        return;
    
    // Send a window focus event
    MCdispatcher->enter(p_event.window);
    // OXT-Beyond: [[ HiDPI ]] in logical coords
    MCPoint t_crossing_loc;
    t_crossing_loc = screentologicalpoint(MCPointMake(p_event.x, p_event.y));
    MCdispatcher->wmfocus(p_event.window, t_crossing_loc.x, t_crossing_loc.y);
}

// IM-2013-08-12: [[ ResIndependence ]] Scale mouse coords to user space
// OXT-Beyond: [[ HiDPI ]] and from the screen's pixels to logical coords
static MCPoint mouse_loc(gdouble p_x, gdouble p_y)
{
    MCGFloat t_scale;
    t_scale = MCResGetPixelScale() * MCLinuxGetLogicalToScreenScale();
    return MCPointMake(p_x / t_scale, p_y / t_scale);
}

void MCScreenDC::HandleMotion(GdkEvent *&x_event)
{
    // Get the most up-to-date motion event
    GdkEvent *t_new_event;
    while (GetFilteredEvent(&motion_event_filter_fn, t_new_event, NULL))
    {
        gdk_event_free(x_event);
        x_event = t_new_event;
    }
    
    const GdkEventMotion& t_event = x_event->motion;
    
    // Update the modifier keys flags
    setmods(t_event.state, 0, 0, False);
    
    MCPoint t_mouseloc;
    t_mouseloc = mouse_loc(t_event.x, t_event.y);
    
    MCStack *t_mousestack;
    t_mousestack = MCdispatcher->findstackd(t_event.window);
    
    // In certain types of modal loops (e.g. drag-and-drop) we may be receiving
    // events from other windows - in that case, the window won't be found and some
    // massaging is required
    if (t_mousestack == NULL && MCInputGetMouseStack())
    {
        // Retain the current mouse stack and adjust the coordinates to be relative
        // to it
        t_mousestack = MCInputGetMouseStack();
        gint ox, oy;
        gdk_window_get_origin(MCInputGetMouseStack()->getwindow(), &ox, &oy);
        t_mouseloc = mouse_loc(t_event.x_root - ox, t_event.y_root - oy);
    }
    
    // IM-2013-10-09: [[ FullscreenMode ]] Update mouseloc with MCscreen getters & setters
    MCscreen->setmouseloc(t_mousestack, t_mouseloc);
    
    // If this is a motion hint event, request the rest
    if (t_event.is_hint)
        gdk_event_request_motions(&t_event);
    
    // Detect if we should start a drag
    if (!dragclick && (MCU_abs(MCInputGetMouseX() - MCInputGetClickX()) > 4 || MCU_abs(MCInputGetMouseY() - MCInputGetClickY()) > 4) && MCInputGetButtons() != 0)
    {
        last_window = t_event.window;
        dragclick = true;
        MCdispatcher->wmdrag(last_window);
        
        // OXT-Beyond: when nothing took what was dragged, the last
        // stack of ours that it was over still has to hear that the
        // drag left it. Until then it takes the pointer's moves for
        // those of the drag, and one comes right below.
        GdkEvent *t_drag_event;
        while (GetFilteredEvent(&drag_event_filter_fn, t_drag_event, NULL))
        {
            DnDClientEvent(t_drag_event);
            gdk_event_free(t_drag_event);
        }
    }
    
    if (t_event.window != MCDebugger::GetWindow())
    {
        MCInputSetEventTime(t_event.time);
        MCdispatcher->wmfocus(t_event.window, t_mouseloc.x, t_mouseloc.y);
    }
}

void MCScreenDC::HandleScroll(const GdkEventScroll& p_event)
{
    // We're not dragging
    dragclick = false;
    
    setmods(p_event.state, 0, 0, False);
    
    MCPoint t_clickloc;
    t_clickloc = mouse_loc(p_event.x, p_event.y);
    
    // IM-2013-10-09: [[ FullscreenMode ]] Update mouseloc and clickloc with MCscreen getters & setters
    MCscreen->setmouseloc(MCdispatcher->findstackd(p_event.window), t_clickloc);
    MCscreen->setclickloc(MCInputGetMouseStack(), t_clickloc);
    
    if (p_event.window == MCDebugger::GetWindow())
        return;
    
    MCInputSetEventTime(p_event.time);
    if (MCInputGetMouseStack() == nil)
        return;
    
    // Find the object that should receive the scroll
    MCObject *t_target = MCInputGetMouseStack()->getcard()->getmfocused();
    if (t_target == NULL)
        t_target = MCInputGetMouseStack()->getcard();
    
    switch (p_event.direction)
    {
        // GDK events are named for the 'natural scrolling' version and interpreted according to system settings
        case GDK_SCROLL_UP:
            t_target->kdown(kMCEmptyString, XK_WheelDown);
            break;
        
        case GDK_SCROLL_DOWN:
            t_target->kdown(kMCEmptyString, XK_WheelUp);
            break;
        
        case GDK_SCROLL_LEFT:
            t_target->kdown(kMCEmptyString, XK_WheelRight);
            break;
        
        case GDK_SCROLL_RIGHT:
            t_target->kdown(kMCEmptyString, XK_WheelLeft);
            break;
        
        default:
            break;
    }
}

// On Linux each second press is one of a double click, and those between them are
// clicks: the third and the fifth as well.
static bool is_double_click(uint32_t p_count)
{
    return p_count != 0 && p_count % 2 == 0;
}

void MCScreenDC::HandleButtonPress(const GdkEventButton& p_event)
{
    // We're not dragging
    dragclick = false;
    
    // Update the mouse button status
    setmods(p_event.state, 0, p_event.button, False);
    
    MCPoint t_clickloc;
    t_clickloc = mouse_loc(p_event.x, p_event.y);
    
    // IM-2013-10-09: [[ FullscreenMode ]] Update mouseloc with MCscreen getters & setters
    // FG-2014-09-22: [[ Bugfix 13225 ]] Update the mouse position before the click
    MCStack *t_mousestack;
    t_mousestack = MCdispatcher->findstackd(p_event.window);
    MCscreen->setmouseloc(t_mousestack, t_clickloc);
    
    // IM-2013-10-09: [[ FullscreenMode ]] Update clicklock with MCscreen getters & setters
    MCscreen->setclickloc(MCInputGetMouseStack(), t_clickloc);
    
    if (p_event.window == MCDebugger::GetWindow())
        return;
    
    MCInputSetEventTime(p_event.time);
    
    // Whether it is one of a double click. (The place is in the window: a second click
    // into another window there, which the first one opened, belongs to the first.)
    uint32_t t_count;
    t_count = m_clicks.Press(p_event.button, t_clickloc, p_event.time, MCInterfacePointerSettings() . double_time, MCInterfacePointerSettings() . double_delta);
    tripleclick = t_count > 2;
    
    // A click into a stack while the keyboard focus is in a window a native layer
    // embeds in a stack (the browser widget's CEF window, which takes the focus when
    // it is clicked) gives the focus back to the clicked stack. The window manager
    // does not: to it the stack's window is still the active window, so the keys went
    // on to the browser.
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
            x11::XSetInputFocus(t_xdisplay, x11::gdk_x11_drawable_get_xid(t_mousestack->getwindow()), RevertToParent, p_event.time);
            gdk_flush();
            gdk_error_trap_pop();
        }
    }
    
    // Was the click on the background window?
    if (backdrop != DNULL && p_event.window == backdrop)
        MCdefaultstackptr->getcard()->message_with_args(MCM_mouse_down_in_backdrop, p_event.button);
    else if (is_double_click(t_count))
        MCdispatcher->wdoubledown(p_event.window, p_event.button);
    else
    {
        if (t_count == 1)
            MCdispatcher->wmfocus(p_event.window, t_clickloc.x, t_clickloc.y);
        MCdispatcher->wmdown(p_event.window, p_event.button);
    }
}

void MCScreenDC::HandleButtonRelease(const GdkEventButton& p_event)
{
    // No longer in a drag-and-drop situation
    dragclick = false;
    
    // Update the current button state
    setmods(p_event.state, 0, p_event.button, True);
    
    if (backdrop != DNULL && p_event.window == backdrop)
    {
        // Don't send mouse events to the backdrop
        MCdefaultstackptr->getcard()->message_with_args(MCM_mouse_up_in_backdrop, p_event.button);
    }
    else if (p_event.window != MCDebugger::GetWindow())
    {
        MCInputSetEventTime(p_event.time);
        if (is_double_click(m_clicks.GetCountOf(p_event.button)))
            MCdispatcher->wdoubleup(p_event.window, p_event.button);
        else
            MCdispatcher->wmup(p_event.window, p_event.button);
    }
}

////////////////////////////////////////////////////////////////////////////////

void MCScreenDC::HandleWindowState(const GdkEventWindowState& p_event)
{
    MCInputSetEventTime(GDK_CURRENT_TIME);
    MCStack *t_target = MCdispatcher->findstackd(p_event.window);
    if (t_target == NULL || (p_event.changed_mask & GDK_WINDOW_STATE_ICONIFIED) == 0)
        return;
    
    // Was the iconified flag set or cleared?
    if (p_event.new_window_state & GDK_WINDOW_STATE_ICONIFIED)
        t_target->iconify();
    else
        t_target->uniconify();
}

// Window geometry has changed. We may need to handle window geometry limits ourselves
void MCScreenDC::HandleConfigure(const GdkEventConfigure& p_event)
{
    MCStack *t_stack = MCdispatcher->findstackd(p_event.window);
    if (t_stack == nil)
        return;
    
    // OXT-Beyond: what the window manager says can be older than what it
    // was asked for last. The stack keeps its rect then
    MCRectangle t_screen_rect, t_rect;
    if (!MCLinuxWindowConfigured(p_event.window, MCRectangleMake(p_event.x, p_event.y, p_event.width, p_event.height), t_screen_rect))
        return;
    t_rect = screentologicalrect(t_screen_rect);
    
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
        MCdispatcher->wreshape(p_event.window, &t_rect);
        return;
    }
    
    GdkGeometry t_geom;
    gint t_new_width, t_new_height;
    guint t_flags = GDK_HINT_MIN_SIZE|GDK_HINT_MAX_SIZE;
    
    t_geom.min_width = t_stack->getminwidth();
    t_geom.max_width = t_stack->getmaxwidth();
    t_geom.min_height = t_stack->getminheight();
    t_geom.max_height = t_stack->getmaxheight();
    
    // OXT-Beyond: [[ HiDPI ]] The limits are in logical coords, the
    // window's size in the screen's pixels.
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
    
    gdk_window_constrain_size(&t_geom, GdkWindowHints(t_flags), t_screen_rect.width, t_screen_rect.height,
                              &t_new_width, &t_new_height);
    
    if (t_new_width != t_screen_rect.width || t_new_height != t_screen_rect.height)
    {
        gdk_window_unmaximize(p_event.window);
        gdk_window_resize(p_event.window, t_new_width, t_new_height);
    }
    
    MCdispatcher->wreshape(p_event.window, &t_rect);
}

////////////////////////////////////////////////////////////////////////////////

void MCScreenDC::HandleSelectionClear(const GdkEventSelection& p_event)
{
    // Tell the appropriate clipboard that it lost ownership
    MCLinuxRawClipboard* t_clipboard = NULL;
    if (p_event.selection == GDK_SELECTION_PRIMARY)
        t_clipboard = static_cast<MCLinuxRawClipboard*> (MCClipboard::GetSystemSelectionClipboard()->GetRawClipboard());
    else if (p_event.selection == GDK_SELECTION_CLIPBOARD)
        t_clipboard = static_cast<MCLinuxRawClipboard*> (MCClipboard::GetSystemClipboard()->GetRawClipboard());
    else if (p_event.selection == MCdndselectionatom)
        t_clipboard = static_cast<MCLinuxRawClipboard*> (MCClipboard::GetSystemDragboard()->GetRawClipboard());
    if (t_clipboard)
        t_clipboard->LostSelection();
    
    // OXT-Beyond: only what another program selects takes the place
    // of what is selected here. When it copied something, the text
    // that was selected in a field no longer was.
    if (p_event.selection == GDK_SELECTION_PRIMARY &&
        p_event.time != MCInputGetEventTime())
    {
        // Clear the active selection
        MCField *t_field = MCField::getactive();
        if (t_field != nil)
            t_field->unselect(False, False);
    }
}

////////////////////////////////////////////////////////////////////////////////

static bool MCExposeEventFilter(GdkEvent *e, void *)
{
    return e->type == GDK_EXPOSE || e->type == GDK_DAMAGE;
}

bool MCLinuxRegionToMCGRegion(GdkRegion*, MCGRegionRef&);

void MCScreenDC::expose()
{
	GdkEvent *event;

    while (true)
    {
        MCGRegionRef t_dirty;
        Window t_window;
        if (GetFilteredEvent(&MCExposeEventFilter, event, NULL))
        {
            GdkEventExpose *eevent = (GdkEventExpose*)event;
            t_window = eevent->window;
            
            MCLinuxRegionToMCGRegion(eevent->region, t_dirty);
            
            gdk_event_free(event);
        }
        else
            break;
        
        MCStack *t_stack;
		t_stack = MCdispatcher -> findstackd(t_window);
		if (t_stack != nil)
			t_stack -> onexpose((MCRegionRef)t_dirty);
        
		MCGRegionDestroy(t_dirty);
    }
}

static bool MCFocusOutFilter(GdkEvent *e, void *)
{
    if (e->type != GDK_FOCUS_CHANGE)
        return false;
    
    if (((GdkEventFocus*)e)->in)
        return false;
    
    return true;
}

void MCScreenDC::waitfocus()
{
	GdkEvent *e;
    gdk_display_sync(dpy);
    if (GetFilteredEvent(&MCFocusOutFilter, e, NULL))
    {
        MCdispatcher->wkunfocus(((GdkEventFocus*)e)->window);
        gdk_event_free(e);
    }
}

Boolean MCScreenDC::istripleclick()
{
	return tripleclick;
}
