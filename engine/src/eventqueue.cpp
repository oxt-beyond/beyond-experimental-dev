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
   Seth Morrow (2026) and Tom Perry (2026); its Git history and CHANGELOG.md
   say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "globals.h"
#include "inputstate.h"
#include "stack.h"
#include "eventqueue.h"
#include "eventqueue-events.h"

#include "graphics_util.h"

////////////////////////////////////////////////////////////////////////////////

typedef bool (*OXTEventQueueFilterCallback)(void *context, OXTEvent *event);

static OXTEvent *s_first_event = nil;
static OXTEvent *s_last_event = nil;

////////////////////////////////////////////////////////////////////////////////

bool OXTEventQueueInitialize(void)
{
	s_first_event = nil;
	s_last_event = nil;
#ifdef FEATURE_PLATFORM_URL
	OXTUrlSendEventsTo(OXTEventQueuePostCustom);
#endif
	return true;
}

void OXTEventQueueFinalize(void)
{
	while(s_first_event != nil)
	{
		OXTEvent *t_event;
		t_event = s_first_event;
		s_first_event = s_first_event -> next;

		switch(t_event -> type)
		{
		case kOXTEventTypeNotify:
			t_event -> notify . callback(t_event -> notify . state, false);
			break;
		default:
			break;
		}

		if (t_event -> type == kOXTEventTypeImeCompose)
			OXTMemoryDeleteArray(t_event -> ime . compose . chars);

		OXTMemoryDelete(t_event);
	}

	s_first_event = nil;
	s_last_event = nil;
}

////////////////////////////////////////////////////////////////////////////////

// The stack that a mouse event is for, nil when it has been deleted since
OXTStack *OXTEventQueueGetMouseEventStack(OXTEvent *p_event)
{
	OXTStackHandle t_stack = p_event -> mouse . stack;
	return t_stack . IsValid() ? t_stack . Get() : nil;
}

static void OXTEventQueueRemoveEvent(OXTEvent *p_event)
{
	if (s_first_event == p_event)
	{
		s_first_event = p_event -> next;
		if (s_first_event == nil)
			s_last_event = nil;
	}
	else
	{
		OXTEvent *t_previous;
		for(t_previous = s_first_event; t_previous -> next != p_event; t_previous = t_previous -> next)
			;
		t_previous -> next = p_event -> next;
		if (s_last_event == p_event)
			s_last_event = t_previous;
	}
}

OXTObjectProxy<OXTStack>* OXTEventQueueGetEventStack(OXTEvent *p_event)
{
	switch(p_event -> type)
	{
		case kOXTEventTypeWindowReshape:
			return p_event -> window . stack;
			
		case kOXTEventTypeMouseFocus:
		case kOXTEventTypeMousePress:
		case kOXTEventTypeMouseWheel:
		case kOXTEventTypeMousePosition:
			return p_event -> mouse . stack;
			
		case kOXTEventTypeKeyFocus:
		case kOXTEventTypeKeyPress:
			return p_event -> key . stack;
			
		case kOXTEventTypeImeCompose:
			return p_event -> ime . stack;
			
		default:
			break;
	}
	
	return nil;
}

void OXTEventQueueDestroyEvent(OXTEvent *p_event)
{
    if (p_event -> type == kOXTEventTypeImeCompose)
        OXTMemoryDeleteArray(p_event -> ime . compose . chars);
    else if (p_event -> type == kOXTEventTypeUpdateMenu)
    {
		OXTObjectHandle(p_event->menu.target).ExternalRelease();
    }
    else if (p_event -> type == kOXTEventTypeMenuPick)
    {
		OXTObjectHandle(p_event->menu.target).ExternalRelease();
        OXTValueRelease(p_event -> menu . pick . string);
    }
    else if (OXTEventQueueGetEventStack(p_event) != nil)
    {
        OXTStackHandle(OXTEventQueueGetEventStack(p_event)).ExternalRelease();
    }
    else if (p_event -> type == kOXTEventTypeCustom)
    {
        p_event -> custom . event -> Destroy();
    }
    
    OXTMemoryDelete(p_event);
}

OXTEvent *OXTEventQueueTakeFirst(void)
{
	OXTEvent *t_event;
	t_event = s_first_event;
	if (t_event == nil)
		return nil;

	if (t_event -> next == nil)
		s_first_event = s_last_event = nil;
	else
		s_first_event = s_first_event -> next;

	return t_event;
}

void OXTEventQueueFlush(OXTStack *p_stack)
{
	bool t_changed;
	do
	{
		t_changed = false;
		for(OXTEvent *t_event = s_first_event; t_event != nil; t_event = t_event -> next)
        {
			OXTStackHandle t_stack = OXTEventQueueGetEventStack(t_event);
            
            // Remove events referencing this stack or any dead stack
            if (t_stack.IsBound() && (!t_stack.IsValid() || t_stack.UnsafeGet() == p_stack))
			{
				OXTEventQueueRemoveEvent(t_event);
				OXTEventQueueDestroyEvent(t_event);
				t_changed = true;
				break;
			}
        }
	}
	while(t_changed);
}

void OXTEventQueueFilter(OXTEventQueueFilterCallback p_callback, void *p_context)
{
	OXTEvent *t_new_first_event, *t_new_last_event;
	t_new_first_event = nil;
	t_new_last_event = nil;
	
	OXTEvent *t_event;
	t_event = s_first_event;
	while(t_event != nil)
	{
		OXTEvent *t_next_event;
		t_next_event = t_event -> next;
		
		if (p_callback(p_context, t_event))
		{
			if (t_new_last_event == nil)
				t_new_first_event = t_event;
			else
				t_new_last_event -> next = t_event;
			t_new_last_event = t_event;
		}
		else
			OXTEventQueueDestroyEvent(t_event);
		
		t_event = t_next_event;
	}
	
	s_first_event = t_new_first_event;
	s_last_event = t_new_last_event;
	
	if (s_last_event != nil)
		s_last_event -> next = nil;
}

// Search through the eventqueue for a mouse click (mousedown followed by mouseup)
// and remove it from the queue. This will also remove all but the last mousemove.
bool OXTEventQueueGetMouseClick(uint32_t p_button)
{
	// Look for the first mouse down event in the queue
	OXTEvent *t_mouse_down, *t_mouse_move;
	t_mouse_down = nil;
    t_mouse_move = nil;
	for(OXTEvent *t_event = s_first_event; t_event != nil; t_event = t_event -> next)
	{
		if (t_event -> type == kOXTEventTypeMousePosition)
			t_mouse_move = t_event;
		if (t_event -> type == kOXTEventTypeMousePress &&
			t_event -> mouse . press . state == kOXTMousePressStateDown &&
		    (p_button == 0 || (uint32_t) t_event -> mouse . press . button == p_button))
		{
			t_mouse_down = t_event;
			break;
		}
	}
	
	if (t_mouse_down == nil)
		return false;
	
	// Look for a subsequent mouse up event in the queue
	OXTEvent *t_mouse_up;
	t_mouse_up = nil;
	for(OXTEvent *t_event = t_mouse_down -> next; t_event != nil; t_event = t_event -> next)
		if (t_event -> type == kOXTEventTypeMousePress &&
			t_event -> mouse . press . state == kOXTMousePressStateUp &&
		    (p_button == 0 || (uint32_t) t_event -> mouse . press . button == p_button))
		{
			t_mouse_up = t_event;
			break;
		}
	
	if (t_mouse_up == nil)
		return false;
	
	// The mouse can have come into the stack with the click: then the event
	// that says so is still in the queue.
	OXTStack *t_stack;
	t_stack = OXTInputGetMouseStack();
	if (t_stack == nil)
		t_stack = OXTEventQueueGetMouseEventStack(t_mouse_up);
	
	OXTInputSetModifiers(t_mouse_up -> mouse . press . modifiers);
	OXTInputSetClickStack(t_stack);
    
    // If there is a mouse-move event then update the clickloc with that position
    // otherwise use the mouse's place.
    if (t_mouse_move != nil)
    {
        // Take into account fullscreenmode.
        OXTPoint t_mouseloc;
        t_mouseloc = OXTPointMake(t_mouse_move->mouse.position.x, t_mouse_move->mouse.position.y);
        if (t_stack != nil)
            t_mouseloc = t_stack->windowtostackloc(t_mouseloc);
        
        OXTInputSetClickLoc(t_mouseloc . x, t_mouseloc . y);
	}
    else
        OXTInputSetClickLoc(OXTInputGetMouseX(), OXTInputGetMouseY());
    
	// Now remove *all* mouse events from the queue up to and including the
	// mouse up.
	OXTEvent *t_event;
	t_event = s_first_event;
	for(;;)
	{
		OXTEvent *t_next;
		t_next = t_event -> next;
		
		if (t_event -> type == kOXTEventTypeMouseFocus ||
			t_event -> type == kOXTEventTypeMousePosition ||
			t_event -> type == kOXTEventTypeMousePress ||
			t_event -> type == kOXTEventTypeMouseWheel)
		{
			OXTEventQueueRemoveEvent(t_event);
			OXTEventQueueDestroyEvent(t_event);
		}
		
		if (t_event == t_mouse_up)
			break;
		
		t_event = t_next;
	}
	
	return true;
}

static bool OXTEventQueueEventIsMouse(OXTEvent *p_event)
{
	return p_event -> type == kOXTEventTypeMouseFocus ||
		p_event -> type == kOXTEventTypeMousePosition ||
		p_event -> type == kOXTEventTypeMousePress ||
		p_event -> type == kOXTEventTypeMouseWheel;
}

////////////////////////////////////////////////////////////////////////////////

static bool OXTEventQueuePost(OXTEventType p_type, OXTEvent*& r_event)
{
	OXTEvent *t_event;
	if (!OXTMemoryNew(t_event))
		return false;

	if (s_last_event == nil)
		s_first_event = s_last_event = t_event;
	else
	{
		s_last_event -> next = t_event;
		s_last_event = t_event;
	}

	t_event -> type = p_type;
	
	// MW-2011-08-16: [[ Wait ]] Ping any running wait loop to make sure it
	//   picks up the new event if it wants to.
	OXTscreen -> pingwait();
	
	r_event = t_event;

	return true;
}

static bool OXTEventQueuePostAtFront(OXTEventType p_type, OXTEvent*& r_event)
{
	OXTEvent *t_event;
	if (!OXTMemoryNew(t_event))
		return false;
	
	if (s_first_event == nil)
		s_first_event = s_last_event = t_event;
	else
	{
		t_event -> next = s_first_event;
		s_first_event = t_event;
	}
	
	t_event -> type = p_type;
	
	// MW-2011-08-16: [[ Wait ]] Ping any running wait loop to make sure it
	//   picks up the new event if it wants to.
	OXTscreen -> pingwait();
	
	r_event = t_event;
	
	return true;
}

//////////

//////////

// IM-2014-02-14: [[ HiDPI ]] Post backing scale changes with window reshape message
OXT_DLLEXPORT_DEF
bool OXTEventQueuePostWindowReshape(OXTStack *p_stack, OXTGFloat p_backing_scale)
{
	// We look through the current event queue, looking for the last window
	// reshape event for this stack and coalesce the event.
	OXTEvent *t_event;
	t_event = nil;
	for(OXTEvent *t_new_event = s_first_event; t_new_event != nil; t_new_event = t_new_event -> next)
    {
        if (t_new_event -> type == kOXTEventTypeWindowReshape)
        {
            OXTStackHandle t_stack = t_new_event->window.stack;
            if (t_stack.IsValid() && t_stack == p_stack)
            {
                t_event = t_new_event;
            }
        }
    }

	// If we found an event, remove it since we are about to replace it
	// with a more recent mouse position event.
	if (t_event != nil)
	{
		OXTEventQueueRemoveEvent(t_event);
		OXTEventQueueDestroyEvent(t_event);
	}

	if (!OXTEventQueuePost(kOXTEventTypeWindowReshape, t_event))
		return false;
	
	t_event -> window . stack = p_stack->GetHandle().ExternalRetain();
	t_event -> window . scale = p_backing_scale;
	
	return true;
}

//////////

static bool OXTEventQueuePostMouse(OXTEventType p_type, OXTStack *p_stack, uint32_t p_time, OXTEvent*& r_event)
{
	if (p_stack == nil)
		return false;

	if (!OXTEventQueuePost(p_type, r_event))
		return false;

	r_event -> mouse . stack = p_stack->GetHandle().ExternalRetain();
	r_event -> mouse . time = p_time;

	return true;
}

OXT_DLLEXPORT_DEF
bool OXTEventQueuePostMouseFocus(OXTStack *p_stack, uint32_t p_time, bool p_inside)
{
	OXTEvent *t_event;
	if (!OXTEventQueuePostMouse(kOXTEventTypeMouseFocus, p_stack, p_time, t_event))
		return false;
	
	t_event -> mouse . focus . inside = p_inside;

	//OXTLog("MouseFocus(%p, %d, %d)", p_stack, p_time, p_inside);
	
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTEventQueuePostMousePress(OXTStack *p_stack, uint32_t p_time, uint32_t p_modifiers, OXTMousePressState p_state, int32_t p_button)
{
	OXTEvent *t_event;
	if (!OXTEventQueuePostMouse(kOXTEventTypeMousePress, p_stack, p_time, t_event))
		return false;

	t_event -> mouse . press . modifiers = p_modifiers;
	t_event -> mouse . press . state = p_state;
	t_event -> mouse . press . button = p_button;
	
	//OXTLog("MousePress(%p, %d, %d, %d, %d)", p_stack, p_time, p_modifiers, p_state, p_button);
	
	return true;
}

bool OXTEventQueuePostMouseWheel(OXTStack *p_stack, uint32_t p_time, uint32_t p_modifiers, int32_t p_dh, int32_t p_dv)
{
	OXTEvent *t_event;
	if (!OXTEventQueuePostMouse(kOXTEventTypeMouseWheel, p_stack, p_time, t_event))
		return false;

	t_event -> mouse . wheel . modifiers = p_modifiers;
	t_event -> mouse . wheel . dh = p_dh;
	t_event -> mouse . wheel . dv = p_dv;

	return true;
}

OXT_DLLEXPORT_DEF
bool OXTEventQueuePostMousePosition(OXTStack *p_stack, uint32_t p_time, uint32_t p_modifiers, int32_t p_x, int32_t p_y)
{
	// We look through the current event queue, looking for the last mouse
	// position event for this stack. If we encounter a press, wheel or focus
	// event, we reset our search.
	OXTEvent *t_event;
	t_event = nil;
	for(OXTEvent *t_new_event = s_first_event; t_new_event != nil; t_new_event = t_new_event -> next)
		if (OXTEventQueueEventIsMouse(t_new_event) &&
			OXTStackHandle(t_new_event->mouse.stack) == p_stack)
		{
			if (t_new_event -> type == kOXTEventTypeMousePosition)
				t_event = t_new_event;
			else
				t_event = nil;
		}
	
	// If we found an event, remove it since we are about to replace it
	// with a more recent mouse position event.
	if (t_event != nil)
	{
		OXTEventQueueRemoveEvent(t_event);
		OXTEventQueueDestroyEvent(t_event);
	}
		
	if (!OXTEventQueuePostMouse(kOXTEventTypeMousePosition, p_stack, p_time, t_event))
		return false;

	t_event -> mouse . position . modifiers = p_modifiers;
	t_event -> mouse . position . x = p_x;
	t_event -> mouse . position . y = p_y;
	
	//OXTLog("MousePosition(%p, %d, %d, %d, %d)", p_stack, p_time, p_modifiers, p_x, p_y);
	
	return true;
}

OXT_DLLEXPORT_DEF
bool OXTEventQueuePostKeyFocus(OXTStack *p_stack, bool p_owner)
{
	OXTEvent *t_event;
	if (!OXTEventQueuePost(kOXTEventTypeKeyFocus, t_event))
		return false;

	t_event -> key . stack = p_stack->GetHandle().ExternalRetain();
	t_event -> key . focus . owner = p_owner;

	return true;
}

OXT_DLLEXPORT_DEF
bool OXTEventQueuePostKeyPress(OXTStack *p_stack, uint32_t p_modifiers, uint32_t p_char_code, uint32_t p_key_code, OXTEventKeyState p_key_state)
{
	OXTEvent *t_event;
	if (!OXTEventQueuePost(kOXTEventTypeKeyPress, t_event))
		return false;

	t_event -> key . stack = p_stack->GetHandle().ExternalRetain();
	t_event -> key . press . modifiers = p_modifiers;
	t_event -> key . press . char_code = p_char_code;
	t_event -> key . press . key_code = p_key_code;
	t_event -> key . press . state = p_key_state;

	return true;
}

OXT_DLLEXPORT_DEF
bool OXTEventQueuePostImeCompose(OXTStack *p_stack, bool p_enabled, uint32_t p_offset, const uint16_t *p_chars, uint32_t p_char_count)
{
	// Fix for menu crash: Check for null stack pointer
	if (p_stack == nullptr)
		return false;
	
	uint16_t *t_new_chars;
	if (!OXTMemoryNewArray(p_char_count, t_new_chars))
		return false;

	OXTEvent *t_event;
	if (!OXTEventQueuePost(kOXTEventTypeImeCompose, t_event))
	{
		OXTMemoryDeleteArray(t_new_chars);
		return false;
	}

	t_event -> ime . stack = p_stack->GetHandle().ExternalRetain();
	t_event -> ime . compose . enabled = p_enabled;
	t_event -> ime . compose . offset = p_offset;
	t_event -> ime . compose . chars = t_new_chars;
	t_event -> ime . compose . char_count = p_char_count;

	OXTMemoryCopy(t_new_chars, p_chars, sizeof(uint16_t) * p_char_count);

	return true;
}

bool OXTEventQueuePostCustom(OXTCustomEvent *p_event)
{
	bool t_success;
	t_success = true;
	
	OXTEvent *t_event;
	t_event = nil;
	if (t_success)
		t_success = OXTEventQueuePost(kOXTEventTypeCustom, t_event);
    
	if (t_success)
		t_event -> custom . event = p_event;
	
	return t_success;
}

bool OXTEventQueuePostCustomAtFront(OXTCustomEvent *p_event)
{
	bool t_success;
	t_success = true;
	
	OXTEvent *t_event;
	t_event = nil;
	if (t_success)
		t_success = OXTEventQueuePostAtFront(kOXTEventTypeCustom, t_event);
	
	if (t_success)
		t_event -> custom . event = p_event;
	
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

#ifdef _MOBILE

bool OXTEventQueuePostTouch(OXTStack *p_stack, OXTEventTouchPhase p_phase, uint32_t p_id, uint32_t p_taps, int32_t p_x, int32_t p_y)
{
	OXTEvent *t_event = nil;
	
	// If there is an existing unhandled touch move event in the queue, this new
	// one can be coalesced with it.
	bool t_existing = false;
	if (p_phase == kOXTEventTouchPhaseMoved)
	{
		for(OXTEvent *t_new_event = s_first_event; t_new_event != nil; t_new_event = t_new_event->next)
		{
			if (t_new_event -> type == kOXTEventTypeTouch &&
				OXTStackHandle(t_new_event->touch.stack) == p_stack &&
				t_new_event->touch.id == p_id &&
				t_new_event->touch.phase == p_phase)
			{
				t_event = t_new_event;
				t_existing = true;
			}
		}
	}
	
	// If there was no existing event, create and add a new one
	if (t_event == nil &&
		!OXTEventQueuePost(kOXTEventTypeTouch, t_event))
		return false;
	
	// Store a reference to the stack if this is a newly-created event
	if (!t_existing)
		t_event->touch.stack = p_stack->GetHandle().ExternalRetain();
	
	// Set the touch event parameters
	t_event -> touch . phase = p_phase;
	t_event -> touch . id = p_id;
	t_event -> touch . taps = p_taps;
	t_event -> touch . x = p_x;
	t_event -> touch . y = p_y;
	
	return true;
}

bool OXTEventQueuePostMotion(OXTStack *p_stack, OXTEventMotionType p_type, uint32_t p_timestamp)
{
	OXTEvent *t_event;
	if (!OXTEventQueuePost(kOXTEventTypeMotion, t_event))
		return false;
	
	t_event -> motion . stack = p_stack->GetHandle().ExternalRetain();
	t_event -> motion . type = p_type;
	
	return true;	
}

////////////////////////////////////////////////////////////////////////////////

static bool clear_touches_filter(void *p_context, OXTEvent *p_event)
{
	// MW-2011-03-30: [[ Bug ]] Don't clear the 'MouseFocus' messages as this
	//   stops later mouse downs from working!
	if (p_event -> type == kOXTEventTypeMousePosition ||
		p_event -> type == kOXTEventTypeMousePress ||
		p_event -> type == kOXTEventTypeMouseWheel ||
		p_event -> type == kOXTEventTypeTouch)
		return false;
	
	return true;
}

void OXTEventQueueClearTouches(void)
{
	OXTEventQueueFilter(clear_touches_filter, nil);
}

#endif
