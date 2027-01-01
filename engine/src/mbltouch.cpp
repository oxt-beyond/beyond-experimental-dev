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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "stack.h"
#include "card.h"
#include "widget.h"
#include "widget-events.h"
#include "globals.h"
#include "graphics_util.h"
#include "currentstacks.h"
#include "eventqueue-events.h"

#include "mbltouch.h"
#include "mblnames.h"

////////////////////////////////////////////////////////////////////////////////

struct OXTTouch
{
	OXTTouch *next;
	uint32_t id;
	int32_t x, y;
	OXTObjectHandle target;
};

static OXTTouch *s_touches = nil;
static bool s_touches_for_widget = false;

// What happened to one of them, at a place in the stack's window
static void OXTTouchHandle(OXTStack *p_stack, OXTEventTouchPhase p_phase, uint32_t p_id, uint32_t p_taps, int32_t x, int32_t y)
{
    /* Touch messages might flow to a widget, or to a control.
     *
     * If a widget handles the first touch in a sequence, then the sequence is
     * considered grabbed by the widget event manager and should receive all
     * subsequent touch events in the sequence.
     *
     * If a widget does not handle the first touch in a sequence, then the
     * sequence is considered not grabbed by the widget event manager and no
     * touch events should flow into the widget event manager. */

	OXTTouch *t_previous_touch;
	t_previous_touch = nil;
	
	OXTTouch *t_touch;
	t_touch = nil;
	
	OXTObject *t_target;
	t_target = nil;
	
	// IM-2013-09-30: [[ FullscreenMode ]] Translate touch location to stack coords
	OXTPoint t_touch_loc;
	t_touch_loc = p_stack->view_viewtostackloc(OXTPointMake(x, y));

    /* OXT-Beyond: when the widget that has the fingers is deleted, those that
     * are still down are nobody's, and this one is the first again. (The app
     * stopped here: the touch or the widget that it was asked for was gone) */
    if (p_phase == kOXTEventTouchPhaseBegan && s_touches_for_widget &&
        (s_touches == nil || !(s_touches -> target).IsValid()))
        OXTTouchForgetAll();

    /* If true, then the event should be passed to the widget event manager
     * first. If the touches are already grabbed by a widget then the event
     * must be passed to the widget event manager. */
    bool t_widget_first = s_touches_for_widget;

    if (p_phase != kOXTEventTouchPhaseBegan)
    {
        for(t_touch = s_touches; t_touch != nil; t_previous_touch = t_touch, t_touch = t_touch -> next)
            if (t_touch -> id == p_id)
                break;
        
        /* If there is a touch, fetch the target and delete the touch record if it
         * is ending or cancelling a touch. */
        if (t_touch != nil)
        {
			if ((t_touch -> target).IsValid())
			{
				t_target = t_touch -> target;
			}
			
            // MW-2011-09-05: [[ Bug 9683 ]] Make sure we remove (and delete the touch) here if
            //   it is 'end' or 'cancelled' so that a cleartouches inside an invoked handler
            //   doesn't cause a crash.			
            if (p_phase == kOXTEventTouchPhaseEnded ||
				p_phase == kOXTEventTouchPhaseCancelled ||
				!(t_touch -> target).IsValid())
            {
                if (t_previous_touch == nil)
                    s_touches = t_touch -> next;
                else
                    t_previous_touch -> next = t_touch -> next;
                
                delete t_touch;
            }
        }
    }
    else
    {
        t_touch = new (nothrow) OXTTouch;
        t_touch -> next = s_touches;
        t_touch -> id = p_id;

        /* If the touch sequence isn't for widgets, then we must find a control
         * to send the event to. In this case, if this is the first touch in 
         * a sequence *and* the target is a widget, we must allow the widget
         * event manager to have a look at it. */
        if (!s_touches_for_widget)
        {
            t_target = p_stack -> getcurcard() -> hittest(t_touch_loc.x, t_touch_loc.y);
            if (t_target != nullptr)
            {
                if (t_touch->next == nullptr &&
                    t_target->gettype() == CT_WIDGET)
                {
                    t_widget_first = true;
                }
            
                t_touch -> target = t_target -> GetHandle();
            }
        }
        else
        {
            t_target = s_touches -> target;
            t_touch -> target = t_target -> GetHandle();
        }
        
        s_touches = t_touch;
    }
    
	if (t_target != nil)
	{
        /* If the touch must be passed to the widget event manager then do that
         * first. */
        if (t_widget_first)
        {
            /* If the widget handled the touch, or a widget has grabbed all
             * touches in a sequence (s_touches_for_widget == true), then
             * make sure all future touches are handled by the widget em and
             * don't fall through to the engine. */
            if (OXTWidgetGetEventManager()->event_touch(OXTObjectCast<OXTWidget>(t_target),
                                                  p_id, p_phase, t_touch_loc.x, t_touch_loc.y) ||
                s_touches_for_widget)
            {
                /* If this was touch event caused the sequence to end, then
                 * make sure future touch events reconsider the target. */
                s_touches_for_widget = s_touches != nullptr;
                return;
            }
        }
        
        switch(p_phase)
        {
            case kOXTEventTouchPhaseBegan:
                t_target -> message_with_args(OXTM_touch_start, p_id);
                break;
            case kOXTEventTouchPhaseMoved:
                t_target -> message_with_args(OXTM_touch_move, p_id, t_touch_loc.x, t_touch_loc.y);
                break;
            case kOXTEventTouchPhaseEnded:
                t_target -> message_with_args(OXTM_touch_end, p_id);
                break;
            case kOXTEventTouchPhaseCancelled:
                t_target -> message_with_args(OXTM_touch_release, p_id);
                break;
        }
	}
}

void OXTTouchForgetAll(void)
{
	while(s_touches != nil)
	{
		OXTTouch *t_touch;
		t_touch = s_touches;
		s_touches = s_touches -> next;
		
		delete t_touch;
	}

	s_touches_for_widget = false;
}

void OXTTouchDispatchEvent(OXTEvent *p_event)
{
	if (p_event -> type == kOXTEventTypeTouch)
	{
		OXTStackHandle t_stack(p_event -> touch . stack);
		if (t_stack)
			OXTTouchHandle(t_stack, p_event -> touch . phase, p_event -> touch . id, p_event -> touch . taps, p_event -> touch . x, p_event -> touch . y);
		return;
	}

	OXTNameRef t_message = nil;
	switch (p_event -> motion . type)
	{
		case kOXTEventMotionShakeBegan:
			t_message = OXTM_motion_start;
			break;
		case kOXTEventMotionShakeEnded:
			t_message = OXTM_motion_end;
			break;
		case kOXTEventMotionShakeCancelled:
			t_message = OXTM_motion_release;
			break;
	}

	OXTDefaultStackGet() -> getcurcard() -> message_with_valueref_args(t_message, OXTSTR("shake"));
}
