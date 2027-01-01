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

////////////////////////////////////////////////////////////////////////////////

// Whether a mouse event is for the stack that the mouse is in
static bool OXTEventQueueIsForMouseStack(OXTEvent *p_event)
{
	OXTStack *t_stack = OXTEventQueueGetMouseEventStack(p_event);
	return t_stack != nil && t_stack == OXTInputGetMouseStack();
}

static void OXTEventQueueDispatchEvent(OXTEvent *p_event)
{
	OXTEvent *t_event;
	t_event = p_event;

	OXTObject *t_menu;
	t_menu = OXTdispatcher -> getmenu();

	switch(t_event -> type)
	{
	case kOXTEventTypeNotify:
		t_event -> notify . callback(t_event -> notify . state, true);
		break;
			
	case kOXTEventTypeQuitApp:
	{
		switch(OXTDefaultStackGet()->getcard()->message(OXTM_shut_down_request))
		{
			case ES_PASS:
			case ES_NOT_HANDLED:
				OXTDefaultStackGet()->getcard()->message(OXTM_shut_down);
				OXTEngineQuitAndExitHandlers();
				break;
			default:
				break;
		}
	}
	break;

	case kOXTEventTypeSuspendApp:
		OXTDefaultStackGet()->getcard()->message(OXTM_suspend);
		break;
		
	case kOXTEventTypeResumeApp:
		OXTDefaultStackGet()->getcard()->message(OXTM_resume);
		break;
			
	case kOXTEventTypeUpdateMenu:
	{
		OXTObjectHandle t_target = t_event->menu.target;
		if (t_target.IsValid())
			t_target->message_with_valueref_args(OXTM_mouse_down, kOXTEmptyString);
	}
	break;

	case kOXTEventTypeMenuPick:
	{
		OXTObjectHandle t_target = t_event->menu.target;
		if (t_target.IsValid())
            // SN-2014-06-23: pick updated to StringRef
			t_target->message_with_valueref_args(OXTM_menu_pick, t_event -> menu . pick . string);
	}
	break;
			
	case kOXTEventTypeWindowReshape:
    {
		OXTStackHandle t_stack = t_event->window.stack;
        if (t_stack.IsValid())
        {
            t_stack->view_setbackingscale(t_event->window.scale);
            t_stack->view_configure(true);
        }
		break;
    }
			
	case kOXTEventTypeMouseFocus:
		if (t_event -> mouse . focus . inside)
		{
			// (a stack that is gone has no mouse: on a Mac its events stay in the queue)
			OXTStack *t_stack = OXTEventQueueGetMouseEventStack(t_event);
			if (t_stack == nil)
				break;

			if (OXTInputGetMouseStack() != t_stack)
			{
				OXTInputSetMouseStack(t_stack);
				t_stack -> enter();
			}

			// (a handler of mouseEnter can close the stack, and open or
			// close a menu)
			t_menu = OXTdispatcher -> getmenu();
			OXTObjectKeeper t_keeper(t_menu);
			if (t_menu != nil)
				t_menu -> mfocus(OXTInputGetMouseX(), OXTInputGetMouseY());
			else if (OXTInputGetMouseStack() != nil)
				OXTInputGetMouseStack() -> mfocus(OXTInputGetMouseX(), OXTInputGetMouseY());
		}
		else if (OXTEventQueueIsForMouseStack(t_event))
		{
			OXTInputGetMouseStack() -> munfocus();
			OXTInputSetMouseStack(nil);
		}
		break;

	case kOXTEventTypeMousePress:
		if (OXTEventQueueIsForMouseStack(t_event) || t_menu != nil)
		{
			if (t_event -> mouse . press . state == kOXTMousePressStateDown)
				OXTInputAddButtons(1 << t_event -> mouse . press . button);
			else
				OXTInputRemoveButtons(1 << t_event -> mouse . press . button);

			if (t_event -> mouse . press . state == kOXTMousePressStateDown)
			{
				if (t_event -> mouse . time - s_click_time < OXTInterfacePointerSettings() . double_time &&
					OXTU_abs(OXTInputGetClickX() - OXTInputGetMouseX()) < OXTInterfacePointerSettings() . double_delta &&
					OXTU_abs(OXTInputGetClickY() - OXTInputGetMouseY()) < OXTInterfacePointerSettings() . double_delta)
					s_click_count += 1;
				else
					s_click_count = 0;
                
                OXTInputSetClickLoc(OXTInputGetMouseX(), OXTInputGetMouseY());

				OXTscreen -> queuedmousedown();
			}
			else
				s_click_time = t_event -> mouse . time;

			OXTInputSetEventTime(t_event -> mouse . time);
			OXTInputSetModifiers(t_event -> mouse . press . modifiers);
			OXTInputSetClickStack(OXTInputGetMouseStack());

			OXTObject *t_target;
			t_target = t_menu != nil ? t_menu : OXTInputGetClickStack();
			
			// (a handler can delete what gets the event)
			OXTObjectKeeper t_keeper(t_target);

			if (t_event -> mouse . press . state == kOXTMousePressStateDown)
			{
				OXTInputSetTripleClick(s_click_count == 2);

				if (s_click_count != 1)
					t_target -> mdown(t_event -> mouse . press . button + 1);
				else
					t_target -> doubledown(t_event -> mouse . press . button + 1);
			}
			else if (t_event -> mouse . press . state == kOXTMousePressStateUp)
			{
				if (s_click_count != 1)
					t_target -> mup(t_event -> mouse . press . button + 1, false);
				else
					t_target -> doubleup(t_event -> mouse . press . button + 1);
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
				//t_target -> mup(t_event -> mouse . press . button + 1);
				//t_target -> setstate(False, CS_NO_MESSAGES);
                
                {
                    OXTMessagesLocked t_locked;
                    t_target -> mup(t_event -> mouse . press . button + 1, false);
                }
				
				t_target -> message_with_args(OXTM_mouse_release, t_event -> mouse . press . button + 1);
			}
		}
		break;

	case kOXTEventTypeMouseWheel:
		// Notice that we recompute mfocused twice - this is because calling the key handler
		// could invalidate mfocused in between.
		if (OXTEventQueueIsForMouseStack(t_event))
		{
			OXTObject *mfocused;
			
			mfocused = OXTInputGetMouseStack()->getcard()->getmfocused();
			if (mfocused == NULL)
				mfocused = OXTInputGetMouseStack() -> getcard();
			if (mfocused == NULL)
				mfocused = OXTInputGetMouseStack();
			
			OXTInputSetEventTime(t_event -> mouse . time);
			OXTInputSetModifiers(t_event -> mouse . wheel . modifiers);
			if (t_event -> mouse . wheel . dv != 0)
				mfocused -> kdown(kOXTEmptyString, t_event -> mouse . wheel . dv < 0 ? XK_WheelUp : XK_WheelDown);
			
			// (and the stack may be closed since, too)
			if (OXTInputGetMouseStack() == nil)
				break;
			
			mfocused = OXTInputGetMouseStack()->getcard()->getmfocused();
			if (mfocused == NULL)
				mfocused = OXTInputGetMouseStack() -> getcard();
			if (mfocused == NULL)
				mfocused = OXTInputGetMouseStack();
			
			if (t_event -> mouse . wheel . dh != 0)
				mfocused -> kdown(kOXTEmptyString, t_event -> mouse . wheel . dh < 0 ? XK_WheelLeft : XK_WheelRight);
		}
		break;

	case kOXTEventTypeMousePosition:
		if (OXTEventQueueIsForMouseStack(t_event) || t_menu != nil)
		{
			OXTInputSetEventTime(t_event -> mouse . time);
			OXTInputSetModifiers(t_event -> mouse . position . modifiers);

			OXTObject *t_target;
			t_target = t_menu != nil ? t_menu : OXTInputGetMouseStack();
			
			// IM-2013-09-30: [[ FullscreenMode ]] Translate mouse location to stack coords
			OXTPoint t_mouseloc;
			t_mouseloc = OXTPointMake(t_event->mouse.position.x, t_event->mouse.position.y);
			
			// IM-2013-10-03: [[ FullscreenMode ]] Transform mouseloc based on the mousestack
			// (while a menu is open, the mouse can be in no stack)
			if (OXTInputGetMouseStack() != nil)
				t_mouseloc = OXTInputGetMouseStack()->windowtostackloc(t_mouseloc);
			
			OXTInputSetMouseLoc(t_mouseloc.x, t_mouseloc.y);

			OXTObjectKeeper t_keeper(t_target);
			t_target -> mfocus(t_mouseloc . x, t_mouseloc . y);

			OXTscreen -> queuedmousemove(t_menu != nil);
		}
		break;

	case kOXTEventTypeKeyFocus:
    {
		OXTStackHandle t_stack = t_event->key.stack;
		
		if (t_stack.IsValid())
		{
			if (t_event -> key . focus . owner)
				t_stack->kfocus();
			else
				t_stack->kunfocus();
		}
		break;
    }

	case kOXTEventTypeKeyPress:
		{
			OXTStackHandle t_stack = t_event->key.stack;

			OXTObject *t_target = t_menu != nil ? t_menu : t_stack;
			OXTObjectKeeper t_keeper(t_target);

			OXTInputSetModifiers(t_event -> key . press . modifiers);

			OXTAutoStringRef t_char;

			if (t_event -> key . press . char_code == 0)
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
				if (OXTUnicodeCodepointToSurrogates(t_event->key.press.char_code, t_unichars[0], t_unichars[1]))
					t_length = 2;

				// Now the string is created with the appropriate unicode-capable function
				OXTMust(OXTStringCreateWithChars(t_unichars, t_length, &t_char));
			}

			if (t_event->key.press.state == kOXTEventKeyStateDown || t_event->key.press.state == kOXTEventKeyStatePressed)
				t_target -> kdown(*t_char, t_event -> key . press . key_code);

			if (t_event->key.press.state == kOXTEventKeyStateUp || t_event->key.press.state == kOXTEventKeyStatePressed)
				t_target -> kup(*t_char, t_event -> key . press . key_code);
		}
		break;

	case kOXTEventTypeImeCompose:
		{
			OXTField *t_field = OXTField::getactive();
			if (t_field == nil)
				break;

			if (t_event -> ime . compose . enabled)
				t_field -> startcomposition();
			else
				t_field -> stopcomposition(True, False);

			t_field -> setcompositioncursoroffset(t_event -> ime . compose . offset * 2);

			OXTAutoStringRef t_unichars;
			OXTMust(OXTStringCreateWithChars((const unichar_t *)t_event->ime.compose.chars, t_event->ime.compose.char_count, &t_unichars));
			
			// MW-2012-02-13: [[ Block Unicode ]] Use the new 'finsert' method in
			//   unicode mode.
			t_field -> finsertnew(FT_IMEINSERT, *t_unichars, LCH_UNICODE);

			// (A handler of the messages about the text may have deleted the field)
			t_field = OXTField::getactive();
			if (t_field != nil && t_event -> ime . compose . enabled)
			{
				OXTRectangle r;
				t_field -> getcompositionrect(r, -1);
				OXTModeConfigureIme(t_field -> getstack(), true, r . x, r . y + r . height);
			}
		}
        break;
            
    case kOXTEventTypeCustom:
        t_event -> custom . event -> Dispatch();
        break;
		
	// (What only a phone's engine puts in the queue)
	case kOXTEventTypeTouch:
	case kOXTEventTypeMotion:
#ifdef _MOBILE
		OXTTouchDispatchEvent(t_event);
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
