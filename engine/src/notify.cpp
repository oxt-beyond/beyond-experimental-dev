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

#include "notificationqueue.h"
#include "notify.h"
#include "wakeup.h"

////////////////////////////////////////////////////////////////////////////////

// (It is there until the engine has ended, however it does: a thread that looks up
// an address, say, can still be running then, and nobody waits for it.)
static OXTNotificationQueue& s_queue = *new OXTNotificationQueue(OXTWakeUp);

bool OXTNotifyInitialize(void)
{
	if (s_queue.IsOpen())
		return true;
	// (an engine that nobody can wake still looks here when it wakes by itself)
	// (If the system has none to give, what comes from another thread waits for the end of the
	// engine's sleep)
	(void)OXTWakeUpInitialize();
	s_queue.Open();
	return true;
}

bool OXTNotifyIsInitialized(void)
{
	return s_queue.IsOpen();
}

void OXTNotifyFinalize(void)
{
	s_queue.Close();
}

bool OXTNotifyPush(void (*p_callback)(void *), void *p_state, bool p_block, bool p_safe, bool p_required)
{
	return s_queue.Add(p_callback, p_state, p_block, p_safe, p_required);
}

bool OXTNotifyDispatch(bool p_safe)
{
	return s_queue.Dispatch(p_safe);
}
