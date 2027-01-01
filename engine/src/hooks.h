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

#ifndef __OXT_HOOKS__
#define __OXT_HOOKS__

#include "parsedef.h"

class OXTParameter;

// What a part of the engine has that the rest does not know of: handlers with a name that
// scripts can call (those of the mobile systems, and of the libraries that come with the
// engine), and native controls. Such a part says so when the engine starts (mblhooks.cpp).

// (X_clear_globals calls this: there are none)
void OXTHooksInitialize(void);

////////////////////////////////////////////////////////////////////////////////
//
//  HOOK REGISTRATION
//

struct OXTHookGlobalHandlersDescriptor
{
    bool (*can_handle)(OXTNameRef message_name);
    bool (*handle)(OXTNameRef message, OXTParameter *parameters, Exec_stat& r_result);
};

struct OXTHookNativeControlsDescriptor
{
    bool (*lookup_type)(OXTStringRef name, intenum_t& r_type);
    bool (*lookup_property)(OXTStringRef name, intenum_t& r_type);
    bool (*lookup_action)(OXTStringRef name, intenum_t& r_type);
    bool (*create)(intenum_t type, void*& r_control);
    bool (*action)(intenum_t action, void *control, OXTValueRef *arguments, uindex_t argument_count);
};

enum OXTHookType
{
    kOXTHookGlobalHandlers,
    kOXTHookNativeControls,
};

struct OXTHook;

typedef bool (*OXTHookForEachCallback)(void *context, void *descriptor);

bool OXTHookRegister(OXTHookType type, void *descriptor);
bool OXTHookForEach(OXTHookType type, OXTHookForEachCallback callback, void *context);

////////////////////////////////////////////////////////////////////////////////
//
//  GLOBAL HANDLERS
//

// (Whether there is one is asked in scriptcalls.h)
bool OXTRunGlobalHandler(OXTNameRef message, OXTParameter *parameters, Exec_stat& r_result);

////////////////////////////////////////////////////////////////////////////////
//
//  NATIVE CONTROLS
//

bool OXTLookupNativeControlType(OXTStringRef p_type_name, intenum_t& r_type);
bool OXTLookupNativeControlProperty(OXTStringRef p_name, intenum_t& r_prop);
bool OXTLookupNativeControlAction(OXTStringRef p_name, intenum_t& r_action);
bool OXTCreateNativeControl(intenum_t type, void*& r_control);
bool OXTPerformNativeControlAction(intenum_t action, void *control, OXTValueRef *arguments, uindex_t argument_count);

////////////////////////////////////////////////////////////////////////////////

// The system's own controls, for the script language (mblhooks.cpp)
void OXTMobileRegisterHooks(void);

#endif
