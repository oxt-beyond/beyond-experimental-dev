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

// What Windows does of its own in a standalone's engine

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "currentstacks.h"
#include "mode.h"
#include "oxtstring.h"
#include "stack.h"
#include "w32compat.h"

////////////////////////////////////////////////////////////////////////////////

void OXTModeSetupCrashReporting(void)
{
}

////////////////////////////////////////////////////////////////////////////////

// Pixel scaling can be enabled in standalone mode.
bool OXTModeCanEnablePixelScaling()
{
	return true;
}

// IM-2014-08-08: [[ Bug 12372 ]] Only use pixel scaling in the standalone
// if dpiAwareness has been configured in the application manifest.
bool OXTModeGetPixelScalingEnabled()
{
	OXTAutoMallocPointer<unichar_t> t_value;
	return OXTWin32QueryActCtxSettings(L"dpiAware", &t_value) &&
		0 == wcscmp(*t_value, L"true");
}

////////////////////////////////////////////////////////////////////////////////

// The stack that starts causes a relaunch message, if it has a handler for it.
bool OXTModeHandleRelaunch(OXTStringRef &r_id)
{
	r_id = OXTValueRetain(OXTNameGetString(OXTDefaultStackGet() -> getname()));
	return OXTDefaultStackGet() -> handlesmessage(OXTM_relaunch);
}
