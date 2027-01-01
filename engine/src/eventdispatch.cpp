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
#include "currentstacks.h"
#include "lockmessages.h"
#include "engine-settings.h"
#include "inputstate.h"
#include "interface-settings.h"
#include "stack.h"
#include "card.h"
#include "field.h"
#include "mode.h"
#include "dispatch.h"
#include "eventqueue-events.h"
#include "debug.h"
#include "group.h"
#include "widget-events.h"

#include "graphics_util.h"

#ifdef _MOBILE
#include "mbltouch.h"
#endif

// Gives the events of the engine's own queue (eventqueue.cpp) to the stacks they are for, one at
// each turn of the main loop

////////////////////////////////////////////////////////////////////////////////

static uint32_t s_click_time = 0;
static uint32_t s_click_count = 0;

#if defined(__EMSCRIPTEN__)
// OXT-Beyond: true once the press that a button made has started a drag
// in a web standalone (or would have), so that it starts one at most
static bool s_drag_click = false;
#endif

////////////////////////////////////////////////////////////////////////////////

// Whether a mouse event is for the stack that the mouse is in
static bool OXTEventQueueIsForMouseStack(OXTEvent *p_event)
{
	OXTStack *t_stack = OXTEventQueueGetMouseEventStack(p_event);
	return t_stack != nil && t_stack == OXTInputGetMouseStack();
}

// OXT-Beyond: the mouse goes into a stack's window, or out of it
static void OXTEventQueueDispatchMouseFocus(OXTEvent *p_event)
{
	if (p_event -> mouse . focus . inside)
	{
		// (a stack that is gone has no mouse: on a Mac its events stay in the queue)
		OXTStack *t_stack = OXTEventQueueGetMouseEventStack(p_event);
		if (t_stack == nil)
			return;

		if (OXTInputGetMouseStack() != t_stack)
		{
			OXTInputSetMouseStack(t_stack);
			t_stack -> enter();
		}

		// (a handler of mouseEnter can close the stack, and open or
		// close a menu)
		OXTObject *t_menu = OXTdispatcher -> getmenu();
		OXTObjectKeeper t_keeper(t_menu);
		if (t_menu != nil)
			t_menu -> mfocus(OXTInputGetMouseX(), OXTInputGetMouseY());
		else if (OXTInputGetMouseStack() != nil)
			OXTInputGetMouseStack() -> mfocus(OXTInputGetMouseX(), OXTInputGetMouseY());
	}
	else if (OXTEventQueueIsForMouseStack(p_event))
	{
		OXTInputGetMouseStack() -> munfocus();
		OXTInputSetMouseStack(nil);
	}
}

// OXT-Beyond: whether a press is the first of its place and time, or the second (a double click)...
static void OXTEventQueueCountClick(OXTEvent *p_event)
{
	if (p_event -> mouse . press . state != kOXTMousePressStateDown)
	{
		s_click_time = p_event -> mouse . time;
		return;
	}

	if (p_event -> mouse . time - s_click_time < OXTInterfacePointerSettings() . double_time &&
		OXTU_abs(OXTInputGetClickX() - OXTInputGetMouseX()) < OXTInterfacePointerSettings() . double_delta &&
		OXTU_abs(OXTInputGetClickY() - OXTInputGetMouseY()) < OXTInterfacePointerSettings() . double_delta)
		s_click_count += 1;
	else
		s_click_count = 0;
    
    OXTInputSetClickLoc(OXTInputGetMouseX(), OXTInputGetMouseY());

#if defined(__EMSCRIPTEN__)
	s_drag_click = false;
#endif
}

static void OXTEventQueueDispatchMousePress(OXTEvent *p_event, OXTObject *p_menu)
{
	if (p_event -> mouse . press . state == kOXTMousePressStateDown)
		OXTInputAddButtons(1 << p_event -> mouse . press . button);
	else
		OXTInputRemoveButtons(1 << p_event -> mouse . press . button);

	OXTEventQueueCountClick(p_event);

	OXTInputSetEventTime(p_event -> mouse . time);
	OXTInputSetModifiers(p_event -> mouse . press . modifiers);
	OXTInputSetClickStack(OXTInputGetMouseStack());

	OXTObject *t_target;
	t_target = p_menu != nil ? p_menu : OXTInputGetClickStack();
	
	// (a handler can delete what gets the event)
	OXTObjectKeeper t_keeper(t_target);

	if (p_event -> mouse . press . state == kOXTMousePressStateDown)
	{
		OXTInputSetTripleClick(s_click_count == 2);

		if (s_click_count != 1)
			t_target -> mdown(p_event -> mouse . press . button + 1);
		else
			t_target -> doubledown(p_event -> mouse . press . button + 1);
	}
	else if (p_event -> mouse . press . state == kOXTMousePressStateUp)
	{
		if (s_click_count != 1)
			t_target -> mup(p_event -> mouse . press . button + 1, false);
		else
			t_target -> doubleup(p_event -> mouse . press . button + 1);
	}
	else
	{
		s_click_count = 0;
		OXTInputSetTripleClick(false);
	
		// If the press was 'released' i.e. cancelled then we stop messages, mup then
		// dispatch a mouseRelease message ourselves.
        
        // FG-2013-10-09 [[ Bugfix 11208 ]]
        // CS_NO_MESSAGES only applies to the target and not the controls it contains
        // so the mouse up message (on mouseUp) sets sent when it isn't desired
        // Hopefully nobody depends on the old behaviour...
    
        //t_target -> setstate(True, CS_NO_MESSAGES);
		//t_target -> mup(p_event -> mouse . press . button + 1);
		//t_target -> setstate(False, CS_NO_MESSAGES);
        
        {
            OXTMessagesLocked t_locked;
            t_target -> mup(p_event -> mouse . press . button + 1, false);
        }
		
		t_target -> message_with_args(OXTM_mouse_release, p_event -> mouse . press . button + 1);
	}
}

// OXT-Beyond: what the wheel turns: the control that the mouse is on, or the card
static OXTObject *OXTEventQueueGetWheelTarget(void)
{
	OXTObject *mfocused;
	
	mfocused = OXTInputGetMouseStack()->getcard()->getmfocused();
	if (mfocused == NULL)
		mfocused = OXTInputGetMouseStack() -> getcard();
	if (mfocused == NULL)
		mfocused = OXTInputGetMouseStack();
	return mfocused;
}

static void OXTEventQueueDispatchMouseWheel(OXTEvent *p_event)
{
	OXTInputSetEventTime(p_event -> mouse . time);
	OXTInputSetModifiers(p_event -> mouse . wheel . modifiers);
	if (p_event -> mouse . wheel . dv != 0)
		OXTEventQueueGetWheelTarget() -> kdown(kOXTEmptyString, p_event -> mouse . wheel . dv < 0 ? XK_WheelUp : XK_WheelDown);
	
	// Notice that we recompute mfocused twice - this is because calling the key handler
	// could invalidate mfocused in between.
	// (and the stack may be closed since, too)
	if (OXTInputGetMouseStack() != nil && p_event -> mouse . wheel . dh != 0)
		OXTEventQueueGetWheelTarget() -> kdown(kOXTEmptyString, p_event -> mouse . wheel . dh < 0 ? XK_WheelLeft : XK_WheelRight);
}

static void OXTEventQueueDispatchMousePosition(OXTEvent *p_event, OXTObject *p_menu)
{
	OXTInputSetEventTime(p_event -> mouse . time);
	OXTInputSetModifiers(p_event -> mouse . position . modifiers);

	OXTObject *t_target;
	t_target = p_menu != nil ? p_menu : OXTInputGetMouseStack();
	
	// IM-2013-09-30: [[ FullscreenMode ]] Translate mouse location to stack coords
	OXTPoint t_mouseloc;
	t_mouseloc = OXTPointMake(p_event->mouse.position.x, p_event->mouse.position.y);
	
	// IM-2013-10-03: [[ FullscreenMode ]] Transform mouseloc based on the mousestack
	// (while a menu is open, the mouse can be in no stack)
	if (OXTInputGetMouseStack() != nil)
		t_mouseloc = OXTInputGetMouseStack()->windowtostackloc(t_mouseloc);
	
	OXTInputSetMouseLoc(t_mouseloc.x, t_mouseloc.y);

	OXTObjectKeeper t_keeper(t_target);
	t_target -> mfocus(t_mouseloc . x, t_mouseloc . y);

#if defined(__EMSCRIPTEN__)
	// OXT-Beyond: a web standalone starts a drag as the desktop
	// engines do (w32-mouse.cpp, mac-mouse.mm): when the mouse has
	// moved dragDelta points from where a button went down, while
	// it is still down. The page then follows the drag
	// (OXTScreenDC::dodragdrop(), em-dc.cpp). Mobile engines have
	// no drag and drop.
	if (p_menu == nil && OXTInputGetButtons() != 0 && !s_drag_click &&
		OXTInputGetMouseStack() != nil && OXTInputGetClickStack() == OXTInputGetMouseStack() &&
		(OXTU_abs(OXTInputGetMouseX() - OXTInputGetClickX()) >= OXTInterfacePointerSettings() . drag_delta ||
		 OXTU_abs(OXTInputGetMouseY() - OXTInputGetClickY()) >= OXTInterfacePointerSettings() . drag_delta))
	{
		s_drag_click = true;
		OXTdispatcher -> wmdrag(OXTInputGetMouseStack() -> getwindow());
	}
#endif
}

static void OXTEventQueueDispatchKeyPress(OXTEvent *p_event, OXTObject *p_menu)
{
	OXTStackHandle t_stack = p_event->key.stack;

	OXTObject *t_target = p_menu != nil ? p_menu : t_stack;
	OXTObjectKeeper t_keeper(t_target);

	OXTInputSetModifiers(p_event -> key . press . modifiers);

	OXTAutoStringRef t_char;

	if (p_event -> key . press . char_code == 0)
	{
		// If 'char_code' is 0, then this key press has not generated a
		// character.
		t_char = kOXTEmptyString;
	}
	else
	{
		// Otherwise 'char_code' is the unicode codepoint, so first map to
		// UTF-16 codeunits
		unichar_t t_unichars[2];
		uindex_t t_length = 1;
		if (OXTUnicodeCodepointToSurrogates(p_event->key.press.char_code, t_unichars[0], t_unichars[1]))
			t_length = 2;

		// Now the string is created with the appropriate unicode-capable function
		OXTStringCreateWithChars(t_unichars, t_length, &t_char);
	}

	if (p_event->key.press.state == kOXTEventKeyStateDown || p_event->key.press.state == kOXTEventKeyStatePressed)
		t_target -> kdown(*t_char, p_event -> key . press . key_code);

	if (p_event->key.press.state == kOXTEventKeyStateUp || p_event->key.press.state == kOXTEventKeyStatePressed)
		t_target -> kup(*t_char, p_event -> key . press . key_code);
}

static void OXTEventQueueDispatchImeCompose(OXTEvent *p_event)
{
	OXTField *t_field = OXTField::getactive();
	if (t_field == nil)
		return;

	if (p_event -> ime . compose . enabled)
		t_field -> startcomposition();
	else
		t_field -> stopcomposition(True, False);

	t_field -> setcompositioncursoroffset(p_event -> ime . compose . offset * 2);

	OXTAutoStringRef t_unichars;
	OXTStringCreateWithChars((const unichar_t *)p_event->ime.compose.chars, p_event->ime.compose.char_count, &t_unichars);
	
	// MW-2012-02-13: [[ Block Unicode ]] Use the new 'finsert' method in
	//   unicode mode.
	t_field -> finsertnew(FT_IMEINSERT, *t_unichars, LCH_UNICODE);

	// (A handler of the messages about the text may have deleted the field)
	t_field = OXTField::getactive();
	if (t_field != nil && p_event -> ime . compose . enabled)
	{
		OXTRectangle r;
		t_field -> getcompositionrect(r, -1);
		OXTModeConfigureIme(t_field -> getstack(), true, r . x, r . y + r . height);
	}
}

#ifdef _MOBILE
static void OXTEventQueueDispatchMotion(OXTEvent *p_event)
{
	OXTNameRef t_message;
	OXTStringRef t_motion;
	switch(p_event -> motion . type)
	{
		case kOXTEventMotionShakeBegan:
			t_motion = OXTSTR("shake");
			t_message = OXTM_motion_start;
			break;
		case kOXTEventMotionShakeEnded:
			t_motion = OXTSTR("shake");
			t_message = OXTM_motion_end;
			break;
		case kOXTEventMotionShakeCancelled:
			t_motion = OXTSTR("shake");
			t_message = OXTM_motion_release;
			break;
	}
	
	OXTDefaultStackGet() -> getcurcard() -> message_with_valueref_args(t_message, t_motion);
}
#endif

static void OXTEventQueueDispatchEvent(OXTEvent *p_event)
{
	OXTObject *t_menu;
	t_menu = OXTdispatcher -> getmenu();

	switch(p_event -> type)
	{
	case kOXTEventTypeWindowReshape:
    {
		OXTStackHandle t_stack = p_event->window.stack;
        if (t_stack.IsValid())
        {
            t_stack->view_setbackingscale(p_event->window.scale);
            t_stack->view_configure(true);
        }
		break;
    }

	case kOXTEventTypeMouseFocus:
		OXTEventQueueDispatchMouseFocus(p_event);
		break;

	case kOXTEventTypeMousePress:
		if (OXTEventQueueIsForMouseStack(p_event) || t_menu != nil)
			OXTEventQueueDispatchMousePress(p_event, t_menu);
		break;

	case kOXTEventTypeMouseWheel:
		if (OXTEventQueueIsForMouseStack(p_event))
			OXTEventQueueDispatchMouseWheel(p_event);
		break;

	case kOXTEventTypeMousePosition:
		if (OXTEventQueueIsForMouseStack(p_event) || t_menu != nil)
			OXTEventQueueDispatchMousePosition(p_event, t_menu);
		break;

	case kOXTEventTypeKeyFocus:
    {
		OXTStackHandle t_stack = p_event->key.stack;
		
		if (t_stack.IsValid())
		{
			if (p_event -> key . focus . owner)
				t_stack->kfocus();
			else
				t_stack->kunfocus();
		}
		break;
    }

	case kOXTEventTypeKeyPress:
		OXTEventQueueDispatchKeyPress(p_event, t_menu);
		break;

	case kOXTEventTypeImeCompose:
		OXTEventQueueDispatchImeCompose(p_event);
		break;

	case kOXTEventTypeCustom:
		p_event -> custom . event -> Dispatch();
		break;

	case kOXTEventTypeTouch:

	{
#ifdef _MOBILE
		OXTStackHandle t_stack(p_event->touch.stack);
        if (t_stack)
        {
            OXTTouchHandle(t_stack, p_event->touch.phase, p_event->touch.id, p_event->touch.taps, p_event->touch.x, p_event->touch.y);
        }
#else
        OXTUnreachable();
#endif

		break;
	}
		
	case kOXTEventTypeMotion:
#ifdef _MOBILE
		OXTEventQueueDispatchMotion(p_event);
#else
		OXTUnreachable();
#endif
		break;
	}
}

bool OXTEventQueueDispatch(void)
{
	OXTEvent *t_event;
	t_event = OXTEventQueueTakeFirst();
	if (t_event == nil)
		return false;

	// (what is for a stack that is gone is for nobody, also not for an open menu. On a Mac
	// the events of a stack that is deleted stay in the queue)
	OXTStackHandle t_stack = OXTEventQueueGetEventStack(t_event);
	if (!t_stack . IsBound() || t_stack . IsValid())
		OXTEventQueueDispatchEvent(t_event);
	
	OXTEventQueueDestroyEvent(t_event);
	
	return true;
}
