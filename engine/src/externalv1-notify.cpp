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

// How an external's callback gets to the engine's thread: everywhere but on Android
// (externalv1-android.cpp)

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "externalv1.h"

#include "notify.h"

////////////////////////////////////////////////////////////////////////////////

OXTExternalError OXTExternalEngineRunOnMainThread(void *p_callback, void *p_callback_state, OXTExternalRunOnMainThreadOptions p_options)
{
    // MW-2014-10-30: [[ Bug 13875 ]] If either 'JumpTo' flag is specified, we just execute the callback direct.
    if ((p_options & kOXTExternalRunOnMainThreadJumpTo) != 0)
    {
        // The 'JumpTo' option cannot have any other flags set.
        if ((p_options & ~kOXTExternalRunOnMainThreadJumpTo) != 0)
            return kOXTExternalErrorNotImplemented;
        
        ((OXTExternalThreadOptionalCallback)p_callback)(p_callback_state);
        return kOXTExternalErrorNone;
    }
    
	// MW-2013-06-25: [[ DesktopPingWait ]] Pass the correct parameters through
	//   to OXTNotifyPush so that LCObjectPost works.
    // MW-2014-10-23: [[ Bug 13721 ]] Correctly compute the notify flags to pass - in particular
    //   compute the 'required' flag and pass that as that determines the signature of the
    //   callback.
    bool t_block, t_safe, t_required;
    t_block = (p_options & kOXTExternalRunOnMainThreadPost) == kOXTExternalRunOnMainThreadSend;
    t_safe = (p_options & kOXTExternalRunOnMainThreadUnsafe) == kOXTExternalRunOnMainThreadSafe;
    t_required = (p_options & kOXTExternalRunOnMainThreadRequired) == kOXTExternalRunOnMainThreadRequired;
    
    // MW-2014-10-30: [[ Bug 13875 ]] Make sure we return an appropriate error for invalid combinations of flags.
    if (t_block && t_safe)
        return kOXTExternalErrorNotImplemented;
    
	if (!OXTNotifyPush((OXTExternalThreadOptionalCallback)p_callback, p_callback_state, t_block, t_safe, t_required))
		return kOXTExternalErrorOutOfMemory;

	return kOXTExternalErrorNone;
}

////////////////////////////////////////////////////////////////////////////////

// There is nothing that only this system has
OXTExternalError OXTExternalInterfaceQuerySystem(OXTExternalInterfaceQueryTag op, void *r_value)
{
	return kOXTExternalErrorInvalidInterfaceQuery;
}
