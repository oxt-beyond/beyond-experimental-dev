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

// The mouse on macOS: which of the engine's windows has it, its buttons and its clicks,
// and the events of the system about it

#include <Cocoa/Cocoa.h>
#include <Carbon/Carbon.h>

#include "typedefs.h"
#include "platform.h"
#include "platform-internal.h"
#include "globals.h"
#include "interface-settings.h"
#include "clickcounter.h"

#include "mac-internal.h"

////////////////////////////////////////////////////////////////////////////////

// Our mouse handling code relies on getting a stream of mouse move messages
// with screen co-ordinates, and mouse press messages indicating button state
// changes. As we need to handle things like mouse grabbing, and windows popping
// up and moving under the mouse we don't rely on enter/leave from the OS,
// instead we do it ourselves to ensure we never get into unpleasant situations.

// For this to work, we just need the OS to provide us with:
//   - mouse press messages within our own windows
//   - mouse move messages when the mouse moves over our windows *and* when
//     the mouse is down and the mouse is outside our windows.

// What the engine remembers of the mouse from one event to the next
struct OXTMacMouse
{
	// If this is true, then the mouse is currently grabbed so we should defer
	// switching active window until ungrabbed.
	bool grabbed = false;

	// If this is true there was an explicit request for grabbing.
	bool grabbed_explicit = false;

	// This is the currently active window (the one receiving mouse events).
	OXTPlatformWindowRef window = nil;

	// This is the current mask of buttons that are pressed.
	uint32_t buttons = 0;

	// This is the button that is being dragged (if not 0xffffffff).
	uint32_t drag_button = 0xffffffff;

	// Which presses make a double click, and which a triple click. It counts from when
	// a button is let go to when it is pressed again.
	OXTClickCounter clicks;

	// The button that was pressed last, and where on the screen: once the mouse is
	// some way from there with a button down, it drags.
	uint32_t press_button = 0;
	OXTPoint press_screen_position = { 0, 0 };

	// This is the window location in the mouse window that we last posted
	// a position event for.
	OXTPoint position = { INT16_MIN, INT16_MAX };

	// This is the last screen location we received a mouse move message for.
	OXTPoint screen_position = { 0, 0 };

	// Whether the control key was down for a button 0 press.
	bool was_control_click = false;

	// How often something here has changed. A handler that waits for messages lets
	// the next events go first: what has called it compares this, before it goes on
	// with what was so before.
	uint32_t changes = 0;

	// MW-2014-06-11: [[ Bug 12436 ]] This is used to temporarily turn off cursor setting
	//   when doing an user-import snapshot.
	bool cursor_locked = false;

	// The last press or drag with the main button, which a drag and drop begins with
	NSEvent *last_event = nil;

	// (OXTMacPlatformSyncMouseAfterModal says what these are for)
	NSTimer *resync_timer = nil;
	uint32_t resync_attempts = 0;

	// No button is down any more, and nothing says so: a menu, a dialog or a drag and
	// drop has had what it did
	void ForgetButtons(void)
	{
		buttons = 0;
		grabbed = false;
		grabbed_explicit = false;
		drag_button = 0xffffffff;
		was_control_click = false;
		clicks.Reset();
		changes++;
	}
};

static OXTMacMouse s_mouse;

void OXTMacPlatformSetLastMouseEvent(NSEvent *p_event)
{
	if (p_event)
		[p_event retain];
	if (s_mouse.last_event)
		[s_mouse.last_event release];
	s_mouse.last_event = p_event;
}

NSEvent *OXTMacPlatformGetLastMouseEvent(void)
{
	return s_mouse.last_event;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTPlatformGetMouseButtonState(uindex_t p_button)
{
	NSUInteger t_buttons;
	t_buttons = [NSEvent pressedMouseButtons];
	if (p_button == 0)
		return t_buttons != 0;
	if (p_button == 1)
		return (t_buttons & (1 << 0)) != 0;
	if (p_button == 2)
		return (t_buttons & (1 << 2)) != 0;
	if (p_button == 3)
		return (t_buttons & (1 << 1)) != 0;
	return (t_buttons & (1 << (p_button - 1))) != 0;
}

bool OXTPlatformGetMouseClick(uindex_t p_button, OXTPoint& r_location)
{
	// We want to try and remove a whole click from the queue. Which button
	// is determined by p_button and if zero means any button. So, first
	// we search for a mouseDown.
	
	NSAutoreleasePool *t_pool;
	t_pool = [[NSAutoreleasePool alloc] init];
	
	NSUInteger t_down_mask;
	t_down_mask = 0;
	if (p_button == 0 || p_button == 1) 
		t_down_mask |= NSEventMaskLeftMouseDown;
	if (p_button == 0 || p_button == 3) 
		t_down_mask |= NSEventMaskRightMouseDown;
	if (p_button == 0 || p_button == 2) 
		t_down_mask |= NSEventMaskOtherMouseDown;
	
	NSEvent *t_down_event;
	t_down_event = [NSApp nextEventMatchingMask: t_down_mask untilDate: nil inMode: NSEventTrackingRunLoopMode dequeue: NO];
	
	// If there is no mouse down event then there is no click.
	if (t_down_event == nil)
	{
		[t_pool release];
		return false;
	}
	
	// Now search for a matching mouse up event.
	NSUInteger t_up_mask;
	if ([t_down_event buttonNumber] == 0)
	{
		t_down_mask = NSEventMaskLeftMouseDown;
		t_up_mask = NSEventMaskLeftMouseUp;
	}
	else if ([t_down_event buttonNumber] == 1)
	{
		t_down_mask = NSEventMaskRightMouseDown;
		t_up_mask = NSEventMaskRightMouseUp;
	}
	else
	{
		t_down_mask = NSEventMaskOtherMouseDown;
		t_up_mask = NSEventMaskOtherMouseUp;
	}
	
	NSEvent *t_up_event;
	t_up_event = [NSApp nextEventMatchingMask: t_up_mask untilDate: nil inMode: NSEventTrackingRunLoopMode dequeue: NO];
	
	// If there is no mouse up event then there is no click.
	if (t_up_event == nil)
	{
		[t_pool release];
		return false;
	}
	
	// If the up event preceeds the down event, there is no click.
	if ([t_down_event timestamp] > [t_up_event timestamp])
	{
		[t_pool release];
		return false;
	}
	
	// Otherwise, clear out all dragged / move etc. messages up to the mouse up event.
	[NSApp discardEventsMatchingMask: NSEventMaskLeftMouseDragged |
										NSEventMaskRightMouseDragged |
											NSEventMaskOtherMouseDragged |
												NSEventMaskMouseMoved |
													NSEventMaskMouseEntered |
														NSEventMaskMouseExited
						 beforeEvent: t_up_event];
	
	// And finally deque the up event and down event.
	t_down_event = [NSApp nextEventMatchingMask: t_down_mask untilDate: nil inMode: NSEventTrackingRunLoopMode dequeue: YES];
	t_up_event = [NSApp nextEventMatchingMask: t_up_mask untilDate: nil inMode: NSEventTrackingRunLoopMode dequeue: YES];
	
	// Fetch its location.
	NSPoint t_screen_loc;
	if ([t_up_event window] != nil)
		t_screen_loc = [[t_up_event window] convertPointToScreen: [t_up_event locationInWindow]];
	else
		t_screen_loc = [t_up_event locationInWindow];
	
	OXTMacPlatformMapScreenNSPointToOXTPoint(t_screen_loc, r_location);
	
	[t_pool release];
	
	return true;
}

void OXTPlatformGetMousePosition(OXTPoint& r_location)
{
	OXTMacPlatformMapScreenNSPointToOXTPoint([NSEvent mouseLocation], r_location);
}

void OXTPlatformSetMousePosition(OXTPoint p_location)
{
	CGPoint t_point;
	t_point . x = p_location . x;
	t_point . y = p_location . y;
	CGWarpMouseCursorPosition(t_point);
}

void OXTPlatformGetWindowAtPoint(OXTPoint p_loc, OXTPlatformWindowRef& r_window)
{
	NSPoint t_loc_cocoa;
	OXTMacPlatformMapScreenOXTPointToNSPoint(p_loc, t_loc_cocoa);
	
	NSInteger t_number;
	t_number = [NSWindow windowNumberAtPoint: t_loc_cocoa belowWindowWithWindowNumber: 0];
	
	NSWindow *t_window;
	t_window = [NSApp windowWithWindowNumber: t_number];
	NSRect t_content_rect;
    if (t_window != nil && [t_window conformsToProtocol:NSProtocolFromString(@"OXTMovingFrame")])
        t_content_rect = [(NSWindow <OXTMovingFrame>*)t_window movingFrame];
    else
        t_content_rect = [t_window frame];
    
    // MW-2014-05-28: [[ Bug 12437 ]] Seems the window at point uses inclusive co-ords
    //   in the in-rect calculation - so adjust the rect appropriately.
    t_content_rect = [t_window contentRectForFrameRect: t_content_rect];
    
    bool t_is_in_frame;
    t_content_rect . size . width += 1, t_content_rect . size . height += 1;
    t_is_in_frame = NSPointInRect(t_loc_cocoa, t_content_rect);
    
	if (t_window != nil &&
		[[t_window delegate] isKindOfClass: [OXTWindowDelegate class]] &&
		t_is_in_frame)
		r_window = [(OXTWindowDelegate *)[t_window delegate] platformWindow];
	else
		r_window = nil;
}

////////////////////////////////////////////////////////////////////////////////

void OXTMacPlatformLockCursor(void)
{
    s_mouse.cursor_locked = true;
}

void OXTMacPlatformUnlockCursor(void)
{
    s_mouse.cursor_locked = false;
    
    if (s_mouse.window == nil)
        OXTMacPlatformResetCursor();
    else
        OXTMacPlatformHandleMouseCursorChange(s_mouse.window);
}

void OXTPlatformGrabPointer(OXTPlatformWindowRef p_window)
{
	// If we are grabbing for the given window already, do nothing.
	if (s_mouse.grabbed && p_window == s_mouse.window)
	{
		s_mouse.grabbed_explicit = true;
		return;
	}
	
	// If the mouse window is already w, then just grab.
	if (p_window == s_mouse.window)
	{
		s_mouse.grabbed = true;
		s_mouse.grabbed_explicit = true;
		return;
	}
	
	// Otherwise do nothing - the mouse window must be w for us to grab.
	// (If we don't have this rule, then strange things could happen with
	//  mouse presses in different windows!).
}

void OXTPlatformUngrabPointer(void)
{
	// If buttons are down, then ungrab will happen when they are released.
	if (s_mouse.buttons != 0)
		return;
	
	// Otherwise just turn off the grabbed flag.
	s_mouse.grabbed = false;
	s_mouse.grabbed_explicit = false;
}

void OXTMacPlatformHandleMousePress(uint32_t p_button, bool p_new_state)
{
	bool t_state;
	t_state = (s_mouse.buttons & (1 << p_button)) != 0;
	
	// If the state is not different from the new state, do nothing.
	if (p_new_state == t_state)
		return;
	
	// If we are mouse downing with no window, then do nothing.
	if (p_new_state && s_mouse.window == nil)
		return;
	
	// Update the state.
	s_mouse.changes++;
	if (p_new_state)
		s_mouse.buttons |= (1 << p_button);
	else
		s_mouse.buttons &= ~(1 << p_button);
	
	// Record whether it was an explicit grab.
	bool t_grabbed_explicit;
	t_grabbed_explicit = s_mouse.grabbed_explicit;
	
	// If we are grabbed, and mouse buttons are zero, then ungrab.
	// If mouse buttons are zero, then reset the drag button.
	if (s_mouse.buttons == 0)
	{
		s_mouse.grabbed = false;
		s_mouse.grabbed_explicit = false;
		s_mouse.drag_button = 0xffffffff;
	}
		
	// If mouse buttons are non-zero, then grab.
	if (s_mouse.buttons != 0)
		s_mouse.grabbed = true;
	
	// If the control key is down (which we will see as the command key) and if
	// the button is 0, then we actually want to dispatch a button 2.
	if (p_button == 0 &&
		(OXTMacPlatformGetLastModifiers() & kOXTPlatformModifierCommand) != 0 &&
		p_new_state)
	{
		p_button = 2;
		s_mouse.was_control_click = true;
	}
	
	if (!p_new_state &&
		s_mouse.was_control_click && p_button == 0)
		p_button = 2;
		
	// Determine the press state - this can be down, up or release. If
	// the new state is 'up', then we must dispatch a release message
	// if the mouse location is not within the window.
	if (p_new_state)
	{
		s_mouse.press_button = p_button;
		s_mouse.press_screen_position = s_mouse.screen_position;
		
		// (the engine counts the clicks from 0)
		uint32_t t_count;
		t_count = s_mouse.clicks.Press(p_button, s_mouse.screen_position, OXTPlatformGetEventTime(), OXTInterfacePointerSettings() . double_time, OXTInterfacePointerSettings() . double_delta);
		OXTPlatformCallbackSendMouseDown(s_mouse.window, p_button, t_count - 1);
	}
	else
	{
		OXTPoint t_global_pos;
		OXTPlatformMapPointFromWindowToScreen(s_mouse.window, s_mouse.position, t_global_pos);
		
		Window t_new_mouse_window;
		OXTPlatformGetWindowAtPoint(t_global_pos, t_new_mouse_window);
		
		s_mouse.was_control_click = false;
		
		// If the mouse was grabbed explicitly, we send mouseUp not mouseRelease.
		if (t_new_mouse_window == s_mouse.window || t_grabbed_explicit)
		{
			s_mouse.clicks.Release(p_button, OXTPlatformGetEventTime());
			
			// (what this button did: another one may have been pressed since)
			OXTPlatformCallbackSendMouseUp(s_mouse.window, p_button, s_mouse.clicks.GetCountOf(p_button) - 1);
		}
		else
		{
			// Any release causes us to cancel multi-click tracking.
			s_mouse.clicks.Reset();
			
            // MW-2014-06-11: [[ Bug 12339 ]] Only send a mouseRelease message if this wasn't the result of a popup menu.
			OXTPlatformCallbackSendMouseRelease(s_mouse.window, p_button, false);
		}
	}
}

void OXTMacPlatformHandleMouseCursorChange(OXTPlatformWindowRef p_window)
{
    // If the mouse is not currently over the window whose cursor has
    // changed - do nothing.
    if (s_mouse.window != p_window)
        return;
    
    // MW-2014-06-11: [[ Bug 12436 ]] If the cursor is locked, do nothing.
    if (s_mouse.cursor_locked)
        return;
    
    OXTMacPlatformWindow *t_window;
    t_window = (OXTMacPlatformWindow *)p_window;
    
    // MW-2014-06-25: [[ Bug 12634 ]] Make sure we only change the cursor if we are not
    //   within a native view.
    // Note: a Lion-era block that checked the superview's tracking areas to avoid
    // overriding the system resize cursors was removed here.  On modern macOS the
    // superview's tracking areas cover the entire content area (not just resize
    // handles), so that check unconditionally suppressed cursor changes on any
    // resizable stack.  The hitTest below is the correct gate: when the mouse is
    // over a resize handle it sits in the window chrome (outside our view
    // hierarchy), hitTest does not return our view, and we leave the cursor alone.
    if ([t_window -> GetContainerView() hitTest: [t_window -> GetView() mapOXTPointToNSPoint: s_mouse.position]] == t_window -> GetView())
    {
        // Show the cursor attached to the window.
        OXTPlatformCursorRef t_cursor;
        OXTPlatformGetWindowProperty(p_window, kOXTPlatformWindowPropertyCursor, kOXTPlatformPropertyTypeCursorRef, &t_cursor);
        
        // PM-2014-04-02: [[ Bug 12082 ]] IDE no longer crashes when changing an applied pattern
        if (t_cursor != nil)
            OXTPlatformSetCursor(t_cursor);
        // SN-2014-10-01: [[ Bug 13516 ]] Hiding a cursor here is not what we want to happen if a cursor hasn't been found
        else
            OXTMacPlatformResetCursor();
    }
}

void OXTMacPlatformHandleMouseAfterWindowHidden(void)
{
	OXTMacPlatformHandleMouseMove(s_mouse.screen_position);
}

// MW-2014-06-27: [[ Bug 13284 ]] When live resizing starts, leave the window, and enter it again when it finishes.
void OXTMacPlatformHandleMouseForResizeStart(void)
{
    if (s_mouse.window != nil)
        OXTPlatformCallbackSendMouseLeave(s_mouse.window);
}

void OXTMacPlatformHandleMouseForResizeEnd(void)
{
    if (s_mouse.window != nil)
        OXTPlatformCallbackSendMouseEnter(s_mouse.window);
}

// The mouse is in no window of ours any more
static void OXTMacPlatformLeaveMouseWindow(void)
{
	OXTPlatformWindowRef t_window;
	t_window = s_mouse.window;
	if (t_window == nil)
		return;
	
	// (before the message: the mouse can come back while a handler of it waits)
	s_mouse.window = nil;
	s_mouse.changes++;
	
	OXTPlatformCallbackSendMouseLeave(t_window);
	OXTPlatformReleaseWindow(t_window);
}

void OXTMacPlatformHandleMouseMove(OXTPoint p_screen_loc)
{
	uint32_t t_changes;
	t_changes = ++s_mouse.changes;
	
	// Regardless of whether we post a mouse move, update the screen mouse position.
	s_mouse.screen_position = p_screen_loc;
	
	// First compute the window that should be active now.
	OXTPlatformWindowRef t_new_mouse_window;
	if (s_mouse.grabbed)
	{
		// If the mouse is grabbed, the mouse window does not change.
		t_new_mouse_window = s_mouse.window;
	}
	else
	{
		// If the mouse is not grabbed, then we must determine which of our
		// window views we are now over.
		OXTPlatformGetWindowAtPoint(p_screen_loc, t_new_mouse_window);
	}
	
	// If the mouse window has changed, then we must exit/enter.
	bool t_window_changed;
	t_window_changed = t_new_mouse_window != s_mouse.window;
	if (t_window_changed && s_mouse.window != nil)
	{
		OXTMacPlatformLeaveMouseWindow();
		
		// If the mouse has gone on while a script had that message, then what is
		// to be done here has been done, for the place where it is now.
		if (++t_changes != s_mouse.changes)
			return;
		
		// (the script may have closed the window, or opened one)
		OXTPlatformGetWindowAtPoint(p_screen_loc, t_new_mouse_window);
	}
	
	if (t_window_changed && t_new_mouse_window != nil)
	{
		s_mouse.window = t_new_mouse_window;
		OXTPlatformRetainWindow(s_mouse.window);
		
		OXTPlatformCallbackSendMouseEnter(s_mouse.window);
		if (t_changes != s_mouse.changes)
			return;
	}
	
	// If there is no mouse window, reset the cursor to default.
	// MW-2014-06-11: [[ Bug 12436 ]] If the cursor is locked, do nothing.
	if (t_window_changed && s_mouse.window == nil && !s_mouse.cursor_locked)
		OXTMacPlatformResetCursor();
	
	// If we have a new mouse window, then translate screen loc and update.
	if (s_mouse.window != nil)
	{
		OXTPoint t_window_loc;
		OXTPlatformMapPointFromScreenToWindow(s_mouse.window, p_screen_loc, t_window_loc);
		
		if (t_window_changed ||
			t_window_loc . x != s_mouse.position . x ||
			t_window_loc . y != s_mouse.position . y)
		{
			s_mouse.position = t_window_loc;
			
			// Send the mouse move.
			OXTPlatformCallbackSendMouseMove(s_mouse.window, t_window_loc);
			
			// If this is the start of a drag, then send a mouse drag. (Not if a button
			// was pressed only while a script had the move: it was at another place.)
			if (t_changes == s_mouse.changes &&
				s_mouse.buttons != 0 && s_mouse.drag_button == 0xffffffff &&
				(OXTU_abs(p_screen_loc . x - s_mouse.press_screen_position . x) >= OXTInterfacePointerSettings() . drag_delta ||
				 OXTU_abs(p_screen_loc . y - s_mouse.press_screen_position . y) >= OXTInterfacePointerSettings() . drag_delta))
			{
				s_mouse.drag_button = s_mouse.press_button;
				OXTPlatformCallbackSendMouseDrag(s_mouse.window, s_mouse.drag_button);
			}
		}
        
        // MW-2014-04-22: [[ Bug 12253 ]] Ending a drag-drop can cause the mouse window to go.
        // Update the mouse cursor for the mouse window.
        if (s_mouse.window != nil)
            OXTMacPlatformHandleMouseCursorChange(s_mouse.window);
	}
}

void OXTMacPlatformHandleMouseScroll(CGFloat dx, CGFloat dy)
{
	if (s_mouse.window == nil)
		return;
	
	if (dx != 0.0 || dy != 0.0)
		OXTPlatformCallbackSendMouseScroll(s_mouse.window, dx < 0.0 ? -1 : (dx > 0.0 ? 1 : 0), dy < 0.0 ? -1 : (dy > 0.0 ? 1 : 0));
}

void OXTMacPlatformHandleMouseSync(void)
{
	uint32_t t_buttons;
	t_buttons = s_mouse.buttons;
	
	bool t_was_control_click;
	t_was_control_click = s_mouse.was_control_click;
	
	s_mouse.ForgetButtons();
	
	// MW-2014-06-11: [[ Bug 12339 ]] Don't send a mouseRelease message in this case.
	for(uindex_t i = 0; i < 3; i++)
		if ((t_buttons & (1 << i)) != 0 && s_mouse.window != nil)
			OXTPlatformCallbackSendMouseRelease(s_mouse.window, t_was_control_click && i == 0 ? 2 : i, true);

	OXTPoint t_location;
	OXTMacPlatformMapScreenNSPointToOXTPoint([NSEvent mouseLocation], t_location);
	
	OXTMacPlatformHandleMouseMove(t_location);
}

void OXTMacPlatformSyncMouseBeforeDragging(void)
{
	// Release the mouse.
	uindex_t t_button_to_release;
	t_button_to_release = 0xffffffff;
	if (s_mouse.buttons != 0)
	{
		t_button_to_release = s_mouse.drag_button;
		if (t_button_to_release == 0xffffffff)
			t_button_to_release = s_mouse.press_button;
		
		s_mouse.ForgetButtons();
	}
	
	// MW-2014-06-11: [[ Bug 12339 ]] Ensure mouseRelease is sent if drag is starting.
	if (t_button_to_release != 0xffffffff && s_mouse.window != nil)
		OXTPlatformCallbackSendMouseRelease(s_mouse.window, t_button_to_release, false);
	
	OXTMacPlatformLeaveMouseWindow();
}

void OXTMacPlatformSyncMouseAfterTracking(void)
{
	NSEvent *t_event;
	t_event = [NSEvent otherEventWithType:NSEventTypeApplicationDefined
								 location:NSMakePoint(0, 0)
							modifierFlags:0
								timestamp:0
							 windowNumber:0
								  context:NULL
								  subtype:kOXTMacPlatformMouseSyncEvent
									data1:0
									data2:0];
	[NSApp postEvent: t_event atStart: YES];
}

// [[ Bug 525 ]] Native modal panels (NSOpenPanel/NSSavePanel, NSAlert, print
//   panels) keep their window on screen for a short while after runModal
//   returns - the close animation is still running. A single mouse sync
//   posted at that point asks the window server what is under the pointer,
//   gets the still-fading panel back and so leaves s_mouse.window nil until
//   the user physically moves the mouse. How long the panel lingers depends
//   on how it was dismissed and on how quickly the engine gets back to the
//   event loop, so we retry for a short period until the mouse window is
//   re-established.
static const NSTimeInterval kOXTMacPlatformMouseResyncInterval = 0.05;
static const uint32_t kOXTMacPlatformMouseResyncMaxAttempts = 20; // ~1s

static void OXTMacPlatformStopMouseResync(void)
{
    if (s_mouse.resync_timer != nil)
    {
        [s_mouse.resync_timer invalidate];
        [s_mouse.resync_timer release];
        s_mouse.resync_timer = nil;
    }
    s_mouse.resync_attempts = 0;
}

static void OXTMacPlatformPostMouseResyncEvent(void)
{
	NSEvent *t_event;
	t_event = [NSEvent otherEventWithType:NSEventTypeApplicationDefined
								 location:NSMakePoint(0, 0)
							modifierFlags:0
								timestamp:0
							 windowNumber:0
								  context:NULL
								  subtype:kOXTMacPlatformMouseResyncEvent
									data1:0
									data2:0];
	[NSApp postEvent: t_event atStart: NO];
}

void OXTMacPlatformHandleMouseResync(void)
{
    // Only step in while no mouse window has been established and the user
    // isn't in the middle of a press - a real mouse event has already done
    // the job (or is about to), and we must never disturb button state.
    if (s_mouse.window != nil || s_mouse.buttons != 0 || s_mouse.grabbed)
    {
        OXTMacPlatformStopMouseResync();
        return;
    }

	OXTPoint t_location;
	OXTMacPlatformMapScreenNSPointToOXTPoint([NSEvent mouseLocation], t_location);

    // Force the move to be processed even if the pointer hasn't moved.
	OXTMacPlatformHandleMouseMove(t_location);

    if (s_mouse.window != nil)
        OXTMacPlatformStopMouseResync();
}

void OXTMacPlatformSyncMouseAfterModal(void)
{
    // Do the normal (destructive) sync first - this releases any button that
    // was down when the modal started, exactly as after menu tracking.
    OXTMacPlatformSyncMouseAfterTracking();

    // Then keep checking until the panel's window has actually gone.
    OXTMacPlatformStopMouseResync();
    s_mouse.resync_timer = [[NSTimer timerWithTimeInterval: kOXTMacPlatformMouseResyncInterval
                                                   repeats: YES
                                                     block: ^(NSTimer *p_timer) {
        s_mouse.resync_attempts += 1;
        if (s_mouse.resync_attempts > kOXTMacPlatformMouseResyncMaxAttempts)
        {
            OXTMacPlatformStopMouseResync();
            return;
        }
        // Post rather than handle directly so the resulting mouseEnter /
        // mouseMove messages are dispatched from the normal event path.
        OXTMacPlatformPostMouseResyncEvent();
    }] retain];
    [[NSRunLoop currentRunLoop] addTimer: s_mouse.resync_timer forMode: NSRunLoopCommonModes];
}

////////////////////////////////////////////////////////////////////////////////

@implementation OXTWindowView (Mouse)

- (void)mouseDown: (NSEvent *)event
{
	// Save the mouse event for use when starting drag-drop
	OXTMacPlatformSetLastMouseEvent(event);
	
	if (OXTMacPlatformApplicationPseudoModalFor() != nil)
        return;
    
    if ([self useTextInput])
		if ([[self inputContext] handleEvent: event])
			return;
	
	[self handleMousePress: event isDown: YES];
}

- (void)mouseUp: (NSEvent *)event
{
    // Clear the mouse event used when starting drag-drop
    OXTMacPlatformSetLastMouseEvent(nil);

    if (OXTMacPlatformApplicationPseudoModalFor() != nil)
        return;
    
    if ([self useTextInput])
		if ([[self inputContext] handleEvent: event])
			return;
	
	[self handleMousePress: event isDown: NO];
}

- (void)mouseMoved: (NSEvent *)event
{
    if (OXTMacPlatformApplicationPseudoModalFor() != nil)
        return;
    
    [self handleMouseMove: event];
}

- (void)mouseDragged: (NSEvent *)event
{
    // Save the mouse event for use when starting drag-drop
    OXTMacPlatformSetLastMouseEvent(event);

    if (OXTMacPlatformApplicationPseudoModalFor() != nil)
        return;
    
    if ([self useTextInput])
		if ([[self inputContext] handleEvent: event])
			return;
	
	[self handleMouseMove: event];
}

- (void)rightMouseDown: (NSEvent *)event
{
    if (OXTMacPlatformApplicationPseudoModalFor() != nil)
        return;
    
    // [[ Bug ]] When a sheet is shown, for some reason we get rightMouseDown events.
    if ([[self window] attachedSheet] != nil)
        return;
    
	[self handleMousePress: event isDown: YES];
}

- (void)rightMouseUp: (NSEvent *)event
{
    if (OXTMacPlatformApplicationPseudoModalFor() != nil)
    return;
    
    // [[ Bug ]] When a sheet is shown, for some reason we get rightMouseDown events.
    if ([[self window] attachedSheet] != nil)
        return;
    
	[self handleMousePress: event isDown: NO];
}

- (void)rightMouseMoved: (NSEvent *)event
{
    if (OXTMacPlatformApplicationPseudoModalFor() != nil)
        return;
    
    [self handleMouseMove: event];
}

- (void)rightMouseDragged: (NSEvent *)event
{
    if (OXTMacPlatformApplicationPseudoModalFor() != nil)
        return;
    
    [self handleMouseMove: event];
}

- (void)otherMouseDown: (NSEvent *)event
{
    if (OXTMacPlatformApplicationPseudoModalFor() != nil)
        return;
    
    // [[ Bug ]] When a sheet is shown, for some reason we get rightMouseDown events.
    if ([[self window] attachedSheet] != nil)
        return;
    
	[self handleMousePress: event isDown: YES];
}

- (void)otherMouseUp: (NSEvent *)event
{
    if (OXTMacPlatformApplicationPseudoModalFor() != nil)
        return;
    
    // [[ Bug ]] When a sheet is shown, for some reason we get rightMouseDown events.
    if ([[self window] attachedSheet] != nil)
        return;
    
	[self handleMousePress: event isDown: NO];
}

- (void)otherMouseMoved: (NSEvent *)event
{
    if (OXTMacPlatformApplicationPseudoModalFor() != nil)
        return;
    
    [self handleMouseMove: event];
}

- (void)otherMouseDragged: (NSEvent *)event
{
    if (OXTMacPlatformApplicationPseudoModalFor() != nil)
        return;
    
    [self handleMouseMove: event];
}

- (void)mouseEntered: (NSEvent *)event
{
    // MW-2014-04-22: [[ Bug 12255 ]] mouseEntered can get sent before dragEntered and when it is
    //   it isn't possible to tell if a dragging operation is going to start. Thus we don't handle
    //   this message, and rely on the first mouseMove instead.
	//[self handleMouseMove: event];
}

- (void)mouseExited: (NSEvent *)event
{
    if (OXTMacPlatformApplicationPseudoModalFor() != nil)
        return;
    
    [self handleMouseMove: event];
}

- (void)scrollWheel: (NSEvent *)event
{
	OXTMacPlatformHandleModifiersChanged(OXTMacPlatformMapNSModifiersToModifiers([event modifierFlags]));
	
	OXTMacPlatformWindow *t_window;
	t_window = [self platformWindow];
	if (t_window == nil)
		return;
	
	t_window -> ProcessMouseScroll([event deltaX], [event deltaY]);
}

//////////

- (void)handleMouseMove: (NSEvent *)event
{
	OXTMacPlatformHandleModifiersChanged(OXTMacPlatformMapNSModifiersToModifiers([event modifierFlags]));
	
	OXTMacPlatformWindow *t_window;
	t_window = [self platformWindow];
	if (t_window == nil)
		return;
	
	NSPoint t_location;
	t_location = [event locationInWindow];
	if ([event window] != nil)
		t_location = [[event window] convertPointToScreen: t_location];
	
	t_window -> ProcessMouseMove(t_location);
}

- (void)handleMousePress: (NSEvent *)event isDown: (BOOL)pressed
{
	[self handleMouseMove: event];
	
	OXTMacPlatformWindow *t_window;
	t_window = [self platformWindow];
	if (t_window == nil)
		return;
	
	// Swap button numbers 1 and 2.
	NSUInteger t_button;
	if ([event buttonNumber] == 1)
		t_button = 2;
	else if ([event buttonNumber] == 2)
		t_button = 1;
	else
		t_button = [event buttonNumber];
	
	// Before the engine handles it, which may run a script that sets the
	// backdrop to none
	if (!pressed)
		OXTMacPlatformBackdropMouseReleased(t_window);
	
	t_window -> ProcessMousePress(t_button, pressed == YES);
}

@end

////////////////////////////////////////////////////////////////////////////////
