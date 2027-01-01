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

#ifndef __OXT_EVENT_QUEUE__
#define __OXT_EVENT_QUEUE__

#include "graphics.h"

#if defined(__cplusplus)
extern "C" {
#endif

enum OXTMousePressState
{
	kOXTMousePressStateUp,
	kOXTMousePressStateDown,
	kOXTMousePressStateRelease
};

bool OXTEventQueueInitialize(void);
void OXTEventQueueFinalize(void);

bool OXTEventQueueDispatch(void);

void OXTEventQueueFlush(OXTStack *p_stack);

bool OXTEventQueueGetMouseClick(uint32_t p_button);

typedef void (*OXTEventQueueNotifyCallback)(void *state, bool dispatch);

// IM-2014-02-14: [[ HiDPI ]] Post backing scale changes with window reshape message
OXT_DLLEXPORT bool OXTEventQueuePostWindowReshape(OXTStack *stack, OXTGFloat backing_scale);

OXT_DLLEXPORT bool OXTEventQueuePostMouseFocus(OXTStack *stack, uint32_t time, bool inside);
OXT_DLLEXPORT bool OXTEventQueuePostMousePress(OXTStack *stack, uint32_t time, uint32_t modifiers, OXTMousePressState state, int32_t button);
bool OXTEventQueuePostMouseWheel(OXTStack *stack, uint32_t time, uint32_t modifiers, int32_t dh, int32_t dv);
OXT_DLLEXPORT bool OXTEventQueuePostMousePosition(OXTStack *stack, uint32_t time, uint32_t modifiers, int32_t x, int32_t y);

enum OXTEventKeyState
{
	kOXTEventKeyStateDown,
	kOXTEventKeyStateUp,
	// Synthetic down+up key state
	kOXTEventKeyStatePressed,
};

OXT_DLLEXPORT bool OXTEventQueuePostKeyFocus(OXTStack *stack, bool owner);
OXT_DLLEXPORT bool OXTEventQueuePostKeyPress(OXTStack *stack, uint32_t modifiers, uint32_t char_code, uint32_t key_code, OXTEventKeyState key_state);

OXT_DLLEXPORT bool OXTEventQueuePostImeCompose(OXTStack *stack, bool enabled, uint32_t offset, const uint16_t *chars, uint32_t char_count);

enum OXTEventTouchPhase
{
	kOXTEventTouchPhaseBegan,
	kOXTEventTouchPhaseMoved,
	kOXTEventTouchPhaseEnded,
	kOXTEventTouchPhaseCancelled
};

bool OXTEventQueuePostTouch(OXTStack *stack, OXTEventTouchPhase phase, uint32_t ident, uint32_t taps, int32_t x, int32_t y);

enum OXTEventMotionType
{
	kOXTEventMotionShakeBegan,
	kOXTEventMotionShakeCancelled,
	kOXTEventMotionShakeEnded
};

bool OXTEventQueuePostMotion(OXTStack *stack, OXTEventMotionType type, uint32_t timestamp);

// Takes the events of touches and of the mouse out of the queue
void OXTEventQueueClearTouches(void);

#if defined(__cplusplus)
}
#endif

#if defined(__cplusplus)

class OXTCustomEvent
{
public:
	virtual ~OXTCustomEvent() {};
	virtual void Destroy(void) = 0;
	virtual void Dispatch(void) = 0;
};

bool OXTEventQueuePostCustom(OXTCustomEvent *event);
bool OXTEventQueuePostCustomAtFront(OXTCustomEvent *event);

#ifdef FEATURE_PLATFORM_URL
// Where the news of a URL that is loading goes (sysspec-url.cpp): to this queue, from
// when it is there (OXTEventQueueInitialize)
void OXTUrlSendEventsTo(bool (*p_post)(OXTCustomEvent *event));
#endif

#endif /* __cplusplus */


#endif
