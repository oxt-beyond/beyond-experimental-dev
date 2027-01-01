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

// What Android has of its own for externals

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "externalv1.h"

extern void *OXTAndroidGetActivity(void);
extern void *OXTAndroidGetContainer(void);

// MW-2013-06-13: [[ ExternalsApiV5 ]] Methods to get the JavaEnv's.
extern void *OXTAndroidGetScriptJavaEnv(void);
extern void *OXTAndroidGetSystemJavaEnv(void);

// MW-2013-07-25: [[ ExternalsApiV5 ]] Method to get the Engine object.
extern void *OXTAndroidGetEngine(void);

extern bool android_run_on_main_thread(void *p_callback, void *p_callback_state, int p_options);

OXTExternalError OXTExternalEngineRunOnMainThread(void *p_callback, void *p_callback_state, OXTExternalRunOnMainThreadOptions p_options)
{
	if (!android_run_on_main_thread(p_callback, p_callback_state, p_options))
		return kOXTExternalErrorNotImplemented;
	return kOXTExternalErrorNone;
}

////////////////////////////////////////////////////////////////////////////////

OXTExternalError OXTExternalInterfaceQuerySystem(OXTExternalInterfaceQueryTag op, void *r_value)
{
	switch(op)
	{
		case kOXTExternalInterfaceQueryActivity:
			*(void **)r_value = OXTAndroidGetActivity();
			break;
		case kOXTExternalInterfaceQueryContainer:
			*(void **)r_value = OXTAndroidGetContainer();
			break;
			
		// MW-2013-06-13: [[ ExternalsApiV5 ]] Implementation of the script JavaEnv accessor.
		case kOXTExternalInterfaceQueryScriptJavaEnv:
			*(void **)r_value = OXTAndroidGetScriptJavaEnv();
			break;
			
		// MW-2013-06-13: [[ ExternalsApiV5 ]] Implementation of the systen JavaEnv accessor.
		case kOXTExternalInterfaceQuerySystemJavaEnv:
			*(void **)r_value = OXTAndroidGetSystemJavaEnv();
			break;

		// MW-2013-07-25: [[ ExternalsApiV5 ]] Implementation of the Engine accessor.
		case kOXTExternalInterfaceQueryEngine:
			*(void **)r_value = OXTAndroidGetEngine();
			break;

		default:
			return kOXTExternalErrorInvalidInterfaceQuery;
	}

	return kOXTExternalErrorNone;
}
