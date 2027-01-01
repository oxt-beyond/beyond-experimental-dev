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

#include "param.h"
#include "globals.h"
#include "exec.h"
#include "graphics.h"
#include "hooks.h"
#include "mblcontrol.h"

// What a phone adds to the script language when it starts: the system's own controls. Its
// handlers are added in mblmain.cpp, which stands above the dispatcher as they do

////////////////////////////////////////////////////////////////////////////////

extern bool OXTNativeControlCreate(OXTNativeControlType type, OXTNativeControl*& r_control);

// The hooks have an integer for each of the control's enumerations
template<typename Enum, bool (*Lookup)(OXTStringRef, Enum&)>
static bool LookupNativeControl(OXTStringRef p_name, intenum_t& r_value)
{
    Enum t_value;
    if (!Lookup(p_name, t_value))
        return false;
    r_value = t_value;
    return true;
}

static bool CreateNativeControl(intenum_t p_type, void*& r_control)
{
    OXTNativeControl *t_control;
    if (!OXTNativeControlCreate((OXTNativeControlType)p_type, t_control))
        return false;
    r_control = t_control;
    return true;
}

static OXTHookNativeControlsDescriptor s_native_control_desc =
{
    LookupNativeControl<OXTNativeControlType, OXTNativeControl::LookupType>,
    LookupNativeControl<Properties, OXTNativeControl::LookupProperty>,
    LookupNativeControl<OXTNativeControlAction, OXTNativeControl::LookupAction>,
    CreateNativeControl,
    nil,
};

void OXTMobileRegisterHooks(void)
{
    OXTHookRegister(kOXTHookNativeControls, &s_native_control_desc);
}
