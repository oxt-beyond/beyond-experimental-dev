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

#include <Cocoa/Cocoa.h>
#include <Carbon/Carbon.h>

#include "typedefs.h"
#include "platform.h"
#include "platform-internal.h"

#include "mac-internal.h"

////////////////////////////////////////////////////////////////////////////////

// What ends the engine's wait for the events of its windows (OXTPlatformWaitForEvent, which is
// in mac-core.mm), and what is to be done before the next one. Another thread may call
// OXTPlatformBreakWait and OXTMacPlatformScheduleCallback. It needs nothing of the engine.

static NSLock *s_callback_lock = nil;
static bool s_wait_broken = false;

struct OXTCallback
{
	void (*method)(void *);
	void *context;
};

static OXTCallback *s_callbacks = nil;
static uindex_t s_callback_count;

void OXTMacPlatformInitializeBreakWait(void)
{
	s_callback_lock = [[NSLock alloc] init];
}

////////////////////////////////////////////////////////////////////////////////

void OXTPlatformBreakWait(void)
{
    [s_callback_lock lock];
	if (s_wait_broken)
    {
        [s_callback_lock unlock];
        return;
    }
    s_wait_broken = true;
	[s_callback_lock unlock];
    
	NSAutoreleasePool *t_pool;
	t_pool = [[NSAutoreleasePool alloc] init];
	
	NSEvent *t_event;
	t_event = [NSEvent otherEventWithType:NSEventTypeApplicationDefined
								 location:NSMakePoint(0, 0)
							modifierFlags:0
								timestamp:0
							 windowNumber:0
								  context:NULL
								  subtype:kOXTMacPlatformBreakEvent
									data1:0
									data2:0];
	
	[NSApp postEvent: t_event
			 atStart: YES];
	
	[t_pool release];
}

void OXTMacPlatformScheduleCallback(void (*p_callback)(void *), void *p_context)
{
    [s_callback_lock lock];
	/* UNCHECKED */ OXTMemoryResizeArray(s_callback_count + 1, s_callbacks, s_callback_count);
	s_callbacks[s_callback_count - 1] . method = p_callback;
	s_callbacks[s_callback_count - 1] . context = p_context;
    [s_callback_lock unlock];
    
    OXTPlatformBreakWait();
}

////////////////////////////////////////////////////////////////////////////////

void OXTMacPlatformRunScheduledCallbacks(void)
{
	OXTCallback *t_callbacks;
	uindex_t t_callback_count;
	[s_callback_lock lock];
	s_wait_broken = false;
	t_callbacks = s_callbacks;
	t_callback_count = s_callback_count;
	s_callbacks = nil;
	s_callback_count = 0;
	[s_callback_lock unlock];

	for(uindex_t i = 0; i < t_callback_count; i++)
		t_callbacks[i] . method(t_callbacks[i] . context);
	OXTMemoryDeleteArray(t_callbacks);
}

void OXTMacPlatformWaitHasEnded(void)
{
	[s_callback_lock lock];
	s_wait_broken = false;
	[s_callback_lock unlock];
}

////////////////////////////////////////////////////////////////////////////////
