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

#ifndef __OXT_EVENT_QUEUE_EVENTS__
#define __OXT_EVENT_QUEUE_EVENTS__

// What an event in the engine's own queue is made of. Only the queue (eventqueue.cpp) and what
// takes the events out of it and gives them to the stacks (eventdispatch.cpp) need this. Who
// puts an event into the queue does so with the functions of eventqueue.h.

#include "eventqueue.h"
#include "object.h"

////////////////////////////////////////////////////////////////////////////////

enum OXTEventType
{
	kOXTEventTypeNotify,
	
	kOXTEventTypeQuitApp,
	kOXTEventTypeSuspendApp,
	kOXTEventTypeResumeApp,
	
	kOXTEventTypeUpdateMenu,
	kOXTEventTypeMenuPick,
	
	kOXTEventTypeWindowReshape,

	kOXTEventTypeMouseFocus,
	kOXTEventTypeMousePress,
	kOXTEventTypeMouseWheel,
	kOXTEventTypeMousePosition,

	kOXTEventTypeKeyFocus,
	kOXTEventTypeKeyPress,

	kOXTEventTypeImeCompose,

	kOXTEventTypeTouch,
	kOXTEventTypeMotion,
	
	kOXTEventTypeCustom,
};

// Pointers to objects inside this structure shouldn't really be a raw
// OXTObjectProxy* but we can't embed the OXTObjectHandle RAII class here as it
// cannot be placed inside a union (without some C++11 magic).
// [[ C++11 ]] Refactor this to store the handles directly
struct OXTEvent
{
	OXTEvent *next;
	OXTEventType type;
	union
	{
		struct
		{
			OXTEventQueueNotifyCallback callback;
			void *state;
		} notify;

		struct
		{
			OXTObjectProxy<OXTStack>* stack;
			OXTGFloat scale;
		} window;
		
		struct
		{
            
            OXTObjectProxy<>* target;
			union 
			{
				struct
				{
                    // SN-2014-06-23: pick updated to StringRef
					OXTStringRef string;
				} pick;
			};
		} menu;
		
		struct
		{
			uint32_t time;
			OXTObjectProxy<OXTStack>* stack;
			union
			{
				struct
				{
					bool inside;
				} focus;
				struct
				{
					uint32_t modifiers;
					OXTMousePressState state;
					int32_t button;
				} press;
				struct
				{
					uint32_t modifiers;
					int32_t dh, dv;
				} wheel;
				struct
				{
					uint32_t modifiers;
					int32_t x, y;
				} position;
			};
		} mouse;

		struct
		{
			OXTObjectProxy<OXTStack>* stack;
			union
			{
				struct
				{
					bool owner;
				} focus;
				struct
				{
					uint32_t modifiers;
					uint32_t key_code;
					uint32_t char_code;
					OXTEventKeyState state;
				} press;
			};
		} key;

		struct
		{
			OXTObjectProxy<OXTStack>* stack;
			union
			{
				struct
				{
					bool enabled;
					uint32_t offset;
					uint32_t char_count;
					uint16_t *chars;
				} compose;
			};
		} ime;
		
		struct
		{
			OXTObjectProxy<OXTStack>* stack;
			OXTEventTouchPhase phase;
			uint32_t id;
			uint32_t taps;
			int32_t x;
			int32_t y;
		} touch;
		
		struct
		{
			OXTObjectProxy<OXTStack>* stack;
			OXTEventMotionType type;
		} motion;
		
		struct
		{
			OXTCustomEvent *event;
		} custom;
	};
};

////////////////////////////////////////////////////////////////////////////////

// The first event, which is in the queue no more then: nil when there is none. Who takes it
// destroys it
OXTEvent *OXTEventQueueTakeFirst(void);
void OXTEventQueueDestroyEvent(OXTEvent *p_event);

// The stack that an event is for, nil when it is for none
OXTObjectProxy<OXTStack>* OXTEventQueueGetEventStack(OXTEvent *p_event);

// The stack that a mouse event is for, nil when it has been deleted since
OXTStack *OXTEventQueueGetMouseEventStack(OXTEvent *p_event);

////////////////////////////////////////////////////////////////////////////////

#endif
