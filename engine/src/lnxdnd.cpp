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

#include "lnxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
 
#include "dispatch.h"
#include "dragdrop.h"
#include "image.h"
#include "globals.h"
#include "inputstate.h"
#include "clipboard.h"
#include "resolution.h"
#include "redraw.h"
#include "util.h"
#include "saveprops.h"

#include "lnxdc.h"



struct dnd_modal_loop_context
{
    GdkDragContext* drag_context;
    GdkDisplay* display;
};

static void break_dnd_modal_loop(void* context)
{
    dnd_modal_loop_context* t_context = (dnd_modal_loop_context*)context;
    gdk_drag_abort(t_context->drag_context, GDK_CURRENT_TIME);
    gdk_display_pointer_ungrab(t_context->display, GDK_CURRENT_TIME);
}

#ifdef _LINUX_GTK3
// GDK 3 does not pass on the event that ends a drag, GDK_DROP_FINISHED, when
// the GLib main loop reads it: it gives this signal instead. Put the event on
// the queue, where the loop below finds it in its turn, as with GDK 2.
static void dnd_finished(GdkDragContext *p_context, gpointer p_dc)
{
    GdkEvent *t_event = gdk_event_new(GDK_DROP_FINISHED);
    t_event->dnd.context = (GdkDragContext*)g_object_ref(p_context);
    static_cast<OXTScreenDC*>(p_dc)->EnqueueEvent(t_event);
}
#endif

static bool any_event_filter_fn(GdkEvent *p_event, void*)
{
    return p_event->type != GDK_NOTHING;
}

// SN-2014-07-11: [[ Bug 12769 ]] Update the signature - the non-implemented UIDC dodragdrop was called otherwise
OXTDragAction OXTScreenDC::dodragdrop(Window w, OXTDragActionSet p_allowed_actions, OXTImage *p_image, const OXTPoint* p_image_offset)
{
    //fprintf(stderr, "DND: dodragdrop\n");
    // Ensure that the DnD mechanisms are ready for use
    OXTLinuxDragAndDropInitialize(dpy);
    
    // Preserve the modifier state
    uint16_t t_old_modstate = OXTInputGetModifiers();
    
    // Translate the allowed actions into a set of GDK actions
    gint t_possible_actions = 0;
    gint t_suggested_action = 0;
    if (p_allowed_actions & DRAG_ACTION_COPY)
        t_possible_actions |= GDK_ACTION_COPY;
    if (p_allowed_actions & DRAG_ACTION_MOVE)
        t_possible_actions |= GDK_ACTION_MOVE;
    if (p_allowed_actions & DRAG_ACTION_LINK)
        t_possible_actions |= GDK_ACTION_LINK;
    
    // Which is the "best" action that we support?
    if (t_possible_actions & GDK_ACTION_LINK)
        t_suggested_action = GDK_ACTION_LINK;
    else if (t_possible_actions & GDK_ACTION_MOVE)
        t_suggested_action = GDK_ACTION_MOVE;
    else if (t_possible_actions & GDK_ACTION_COPY)
        t_suggested_action = GDK_ACTION_COPY;
    
    // Get the list of supported targets
    OXTLinuxRawClipboard* t_dragboard = static_cast<OXTLinuxRawClipboard*> (OXTClipboard::GetSystemDragboard()->GetRawClipboard());
    OXTAutoDataRef t_targets;
    t_targets.Give(t_dragboard->CopyTargets());
    if (*t_targets == NULL)
        return DRAG_ACTION_NONE;
    
    // Turn it into a GList
    GList* t_target_list = NULL;
    for (uindex_t i = 0; i < OXTDataGetLength(*t_targets)/sizeof(gulong); i++)
    {
        gulong t_atom = reinterpret_cast<const gulong*>(OXTDataGetBytePtr(*t_targets))[i];
        t_target_list = g_list_append(t_target_list, gpointer(t_atom));
    }
    if (t_target_list == NULL)
        return DRAG_ACTION_NONE;
    
    // Screen that we're using
    GdkScreen *t_screen;
    t_screen = gdk_display_get_default_screen(dpy);
    
    // Create a drag-and-drop context for this operation
    GdkDragContext *t_context = gdk_drag_begin(w, t_target_list);
    g_list_free(t_target_list);
#ifdef _LINUX_GTK3
    g_signal_connect(t_context, "dnd-finished", G_CALLBACK(dnd_finished), this);
#endif
    
    // Take ownership of the mouse so that nothing interferes with the drag
    gdk_pointer_grab(w, FALSE,
                                            GdkEventMask(GDK_POINTER_MOTION_MASK|GDK_BUTTON_PRESS_MASK|GDK_BUTTON_RELEASE_MASK),
                                            NULL, NULL, OXTInputGetEventTime());
    
    // We need to know what action was selected so we know whether to delete
    // the data afterwards (as done for move actions)
    OXTDragAction t_action = DRAG_ACTION_NONE;
    
    // Whether it was dropped on something that said it takes it
    bool t_dropped = false;
    
    // Context for breaking out of the modal loop, if required
    dnd_modal_loop_context t_loop_context;
    modal_loop t_modal_loop;
    t_loop_context.drag_context = t_context;
    t_loop_context.display = dpy;
    t_modal_loop.break_function = break_dnd_modal_loop;
    t_modal_loop.context = &t_loop_context;
    modalLoopStart(t_modal_loop);
    
    // Set the cursor
    OXTLinuxDragAndDropSetCursorDragStart(w, p_image);
    
    // Take ownership of the drag-and-drop selection
    t_dragboard->SetClipboardWindow(w);
    GdkAtom t_selection = t_dragboard->GetSelectionAtom();
    gdk_selection_owner_set_for_display(dpy, w, t_selection, GDK_CURRENT_TIME, TRUE);
    
    // (a script can delete the stack that the drag comes from while it lasts)
    g_object_ref(w);
    
    // The drag-and-drop loop
    bool t_dnd_done = false;
    while (!t_dnd_done)
    {
        if (t_modal_loop.broken)
            break;
        
        // Run the GLib event loop to exhaustion
        EnqueueGdkEvents();
        
        // Get the next event from the queue. (OXT-Beyond: what an input method said, to
        // keys that came before the drag, stays there until the drag is over)
        GdkEvent *t_event;
        if (!TakeFilteredEvent(any_event_filter_fn, t_event, NULL))
        {
            // In theory, all events should have already been queued as pending
            // through the GLib main loop. However, that only applies to those
            // that the server has already sent - this function call prompts the
            // server to send any events queued on its end.
            t_event = gdk_event_get();
        }
        
        // If there is still no event, actively wait for one
        if (t_event == NULL)
        {
            // OXT-Beyond: that stack's window gets the release of the button,
            // and the answers of the program that the drag is over. If it is
            // gone, there is nothing to wait for.
            if (OXTdispatcher->findstackd(w) == NULL)
            {
                t_action = DRAG_ACTION_NONE;
                break;
            }
            
            siguser();
            g_main_context_iteration(NULL, TRUE);
            continue;
        }
        
        switch (t_event->type)
        {
            case GDK_KEY_PRESS:
            case GDK_KEY_RELEASE:
            {
                //fprintf(stderr, "DND: key event\n");
                // Update the modifier state with the asynchronous state
                OXTInputSetModifiers(OXTscreen->querymods());
                break;
            }
                
            case GDK_MOTION_NOTIFY:
            {
                //fprintf(stderr, "DND: motion notify\n");
                // OXT-Beyond: (once it is dropped, the drag goes nowhere else)
                if (t_dropped)
                    break;
                
                // Find the window that the motion has moved us into
                GdkWindow *t_dest_window;
                GdkDragProtocol t_protocol;
                gdk_drag_find_window_for_screen(t_context, NULL, t_screen,
                                                t_event->motion.x_root,
                                                t_event->motion.y_root,
                                                &t_dest_window,
                                                &t_protocol);
                
                // Clear the action if we didn't find a target
                if (t_dest_window == NULL)
                {
                    t_action = DRAG_ACTION_NONE;
                    OXTLinuxDragAndDropSetCursorForAction(w, DRAG_ACTION_NONE, p_image);
                }

                // Send a drag motion event
                gdk_drag_motion(t_context, t_dest_window, t_protocol,
                                t_event->motion.x_root, t_event->motion.y_root,
                                GdkDragAction(t_suggested_action),
                                GdkDragAction(t_possible_actions),
                                t_event->motion.time);
                
                break;
            }
                
            case GDK_BUTTON_RELEASE:
            {
                // Drop the item that was being dragged
                //fprintf(stderr, "DND: button release\n");
                if (t_action != DRAG_ACTION_NONE)
                {
                    gdk_drag_drop(t_context, t_event->button.time);
                    t_dropped = true;
                    
                    // OXT-Beyond: another program can want the pointer now, for
                    // a menu that asks what to do with it. (A stack of ours
                    // gets it below)
                    if (!OXTDragDropIsTarget())
                        gdk_display_pointer_ungrab(dpy, t_event->button.time);
                }
                else
                    t_dnd_done = true;
                
                break;
            }
                
            case GDK_SELECTION_REQUEST:
                // The window that the drag is over wants the data, or another
                // program wants what is on the clipboard, which is not what is
                // being dragged
                HandleSelectionRequest(t_event);
                break;
                
            case GDK_PROPERTY_NOTIFY:
            case GDK_DESTROY:
                // One of them has taken a piece of something large
                HandleSelectionTransfer(t_event);
                break;
                
            case GDK_DRAG_ENTER:
                // This is a D&D client event
                DnDClientEvent(t_event);
                break;
                
            case GDK_DRAG_LEAVE:
                // This is a D&D client event
                DnDClientEvent(t_event);
                break;
                
            case GDK_DRAG_MOTION:
                // This is a D&D client event
                DnDClientEvent(t_event);
                break;
                
            case GDK_DRAG_STATUS:
            {
                //fprintf(stderr, "DND: drag status\n");
                // Which action did the destination request?
                GdkDragAction t_gdk_action;
                t_gdk_action = gdk_drag_context_get_selected_action(t_context);

                // Convert to the engine's drag actions
                if (t_gdk_action == GDK_ACTION_LINK)
                    t_action = DRAG_ACTION_LINK;
                if (t_gdk_action == GDK_ACTION_MOVE)
                    t_action = DRAG_ACTION_MOVE;
                if (t_gdk_action == GDK_ACTION_COPY)
                    t_action = DRAG_ACTION_COPY;
                
                // OXT-Beyond: and if it takes nothing, there is none. What the
                // last thing that the drag was over took was left here. So it
                // was dropped all the same: the source got no dragEnd, and on
                // the bare desktop this waited for ever, with the pointer held.
                if (t_gdk_action == 0 && !t_dropped)
                    t_action = DRAG_ACTION_NONE;
                
                // Update the cursor
                OXTLinuxDragAndDropSetCursorForAction(w, t_action, p_image);
                
                break;
            }
                
            case GDK_DROP_START:
                // This is a D&D client event. Note the need to ungrab the
                // pointer, however (just in case the stack needs it)
                gdk_display_pointer_ungrab(dpy, t_event->dnd.time);
                DnDClientEvent(t_event);
                break;
                
            case GDK_DROP_FINISHED:
            {
                //fprintf(stderr, "DND: drop finished\n");
                // Did the drop succeed?
                bool t_success;
                t_success = gdk_drag_drop_succeeded(t_context);
                
                // If we failed, there was no action
                if (!t_success)
                    t_action = DRAG_ACTION_NONE;
                
                // All done
                t_dnd_done = true;
                break;
            }
                
            case GDK_GRAB_BROKEN:
            {
                //fprintf(stderr, "DND: drop broken\n");
                // Drag operation was a failure
                t_action = DRAG_ACTION_NONE;
                t_dnd_done = true;
                break;
            }

		default:
			/* Ignore this event */
			break;
        }
        
        gdk_event_free(t_event);
        
        // Unlock the screen, perform redraw and other cleanup tasks
        OXTU_resetprops(True);
        OXTRedrawUpdateScreen();
        siguser();
    }
    
    modalLoopEnd();
    
    // OXT-Beyond: nothing took it, so the drag leaves what it is over. (A stack
    // of ours gets its dragLeave after the source's dragEnd, as it always did
    // here: OXTScreenDC::handle. It was not told that the drag was over, and
    // took the pointer's moves for those of a drag until the next one)
    if (!t_dropped)
    {
        t_action = DRAG_ACTION_NONE;
        gdk_drag_abort(t_context, GDK_CURRENT_TIME);
    }
    
    // OXT-Beyond: and what was dragged is nobody's now, as GTK leaves it. That is how
    // GNOME on Wayland finds out that a drag is over that was not dropped. (Another
    // program may drag something by now)
    if (gdk_selection_owner_get_for_display(dpy, t_selection) == w)
        gdk_selection_owner_set_for_display(dpy, NULL, t_selection, GDK_CURRENT_TIME, TRUE);
    
    // Other people can now use the pointer
    g_object_unref(t_context);
    gdk_display_pointer_ungrab(dpy, GDK_CURRENT_TIME);
    t_dragboard->SetClipboardWindow(NULL);
    
    // Restore the cursor
    gdk_window_set_cursor(w, NULL);
    g_object_unref(w);
    
    // Restore the original modifier key state
    OXTInputSetModifiers(t_old_modstate);
    
    return t_action;
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::DnDClientEvent(GdkEvent* p_event)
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
            uint16_t t_old_modstate = OXTInputGetModifiers();
            OXTInputSetModifiers(OXTscreen->querymods());
            
            // Ensure our dragboard ownership info is up-to-date
            OXTLinuxRawClipboard* t_dragboard = static_cast<OXTLinuxRawClipboard*>(OXTClipboard::GetSystemDragboard()->GetRawClipboard());
            if (!OXTDragDropIsSource())
               t_dragboard->LostSelection();
            t_dragboard->SetDragContext(p_event->dnd.context);
            
            // We use the destination window as the clipboard window for drag-
            // and-drop operations from outside LiveCode as some sources get
            // confused when the window requesting the data != the drag target
            // window.
            if (!OXTDragDropIsSource())
                t_dragboard->SetClipboardWindow(p_event->dnd.window);
            
            // Handle the event
            OXTdispatcher->wmdragenter(p_event->dnd.window);
            
            // Restore modifier state
            OXTInputSetModifiers(t_old_modstate);
            
            // Also perform a motion so that we have some status to return. If
            // we don't do this, some drag sources will get confused.
            
            // Fall through to the GDK_DRAG_MOTION_CASE
        }
        [[fallthrough]];
            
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
            OXTGFloat t_scale;
            t_scale = OXTLinuxGetLogicalToScreenScale();
            if (t_scale != 1.0)
            {
                wx = uint32_t(int32_t(wx) / t_scale);
                wy = uint32_t(int32_t(wy) / t_scale);
            }
            
            // Temporarily adopt the asynchronous modifier state
            uint16_t t_old_modstate = OXTInputGetModifiers();
            OXTInputSetModifiers(OXTscreen->querymods());
            
            // Handle the event
            OXTDragActionSet t_action;
            t_action = OXTdispatcher->wmdragmove(p_event->dnd.window, wx, wy);
            
            // Restore modifier state
            OXTInputSetModifiers(t_old_modstate);
            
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
            OXTdispatcher->wmdragleave(p_event->dnd.window);
            static_cast<OXTLinuxRawClipboard*>(OXTClipboard::GetSystemDragboard()->GetRawClipboard())->SetDragContext(NULL);
            OXTClipboard::GetSystemDragboard()->FlushData();
            break;
        }
            
        case GDK_DRAG_STATUS:
            // Only sent while we are in a D&D loop so shouldn't happen
            break;
            
        case GDK_DROP_START:
        {
            //fprintf(stderr, "DND: drop start\n");
            // Temporarily adopt the asynchronous modifier state
            uint16_t t_old_modstate = OXTInputGetModifiers();
            OXTInputSetModifiers(OXTscreen->querymods());
            
            // Something was dropped on us
            OXTdispatcher->wmdragdrop(p_event->dnd.window);
            
            // Restore the modifier state
            OXTInputSetModifiers(t_old_modstate);
            
            // Tell the source that we are now finished with it
            gdk_drop_finish(p_event->dnd.context, TRUE, p_event->dnd.time);
            break;
        }
            
        case GDK_DROP_FINISHED:
            // Only sent while we are in a D&D loop so shouldn't happen
            break;

        default:
            break;
    }
}
