/*                                                                     -*-c++-*-

Copyright (C) 2003-2015 LiveCode Ltd.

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

#include <libscript/script.h>

#include "globdefs.h"
#include "parsedef.h"
#include "scriptpt.h"
#include "globals.h"
#include "scriptresult.h"
#include "engine-settings.h"
#include "callstack.h"
#include "variable.h"
#include "stack.h"
#include "dispatch.h"
#include "exec.h"
#include "param.h"
#include "lockmessages.h"

#include "em-font.h"
#include "em-externals.h"

#include <unistd.h>

/* ================================================================
 * Emscripten engine start-up
 * ================================================================ */

static void
OXTEmscriptenBootError(const char *p_message)
{
	OXTLog("Startup error: %s", p_message);
	exit(99);
}

OXT_DLLEXPORT_DEF int
platform_main(int argc, char *argv[], char *envp[])
{
	/* ---------- Core initialisation */
	/* Record the address of the bottom of the stack */
	{
		char magic_stack_base = 0;
		OXTCallStackBegin(&magic_stack_base);
	}

	if (!OXTInitialize())
	{
		OXTEmscriptenBootError("Core initialisation");
	}
    if (!OXTSInitialize())
    {
		OXTEmscriptenBootError("Core System initialisation");
    }
	/* OXT-Beyond: the externals linked into the engine, which a standalone
	 * loads by name */
	OXTEmscriptenRegisterExternals();
	if (!OXTScriptInitialize())
	{
		OXTEmscriptenBootError("LCB VM initialisation");
	}

	/* ---------- Process command-line arguments.
	 * Emscripten usually passes fairly meaningless values here. */

	OXTStringRef *t_argv;
	if (!OXTMemoryNewArray(argc, t_argv))
	{
		OXTEmscriptenBootError("arguments");
	}
	for (int i = 0; i < argc; ++i)
	{
		OXTLog("args: %i: %s", i, argv[i]);

		/* FIXME should probably be UTF-8 */
		if (!OXTStringCreateWithSysString(argv[i], t_argv[i]))
		{
			OXTEmscriptenBootError("argument import");
		}
	}

	/* ---------- Process the environment */
	/* Count env variables */
	int t_envc;
	for (t_envc = 0; envp != nil && envp[t_envc] != nil; ++t_envc);

	/* Import. Note that the envp array is null-terminated */
	OXTStringRef *t_envp;
	if (!OXTMemoryNewArray(t_envc + 1, t_envp))
	{
		OXTEmscriptenBootError("environment");
	}

	for (int i = 0; i < t_envc; ++i)
	{
		OXTLog("env: %s", envp[i]);

		/* FIXME should probably be UTF-8 */
		if (!OXTStringCreateWithSysString(envp[i], t_envp[i]))
		{
			OXTEmscriptenBootError("environment import");
		}
	}

	t_envp[t_envc] = nil; /* null-terminated */

	/* ---------- Engine boot */
    struct X_init_options t_options;
    t_options.argc = argc;
    t_options.argv = t_argv;
    t_options.envp = t_envp;
    t_options.app_code_path = nullptr;
    
	if (!X_init(t_options))
	{
		OXTStringRef t_string = nil;
		OXTExecContext ctxt(nil, nil, nil);
		OXTAutoValueRef t_result;
		if (OXTScriptResultCopy(&t_result))
			ctxt.ConvertToString(*t_result, t_string);

		OXTAutoStringRefAsSysString t_message;
		if (nil != t_string &&
		    t_message.Lock(t_string))
		{
			OXTEmscriptenBootError(*t_message);
		}
		else
		{
			OXTEmscriptenBootError("unknown boot failure");
		}
	}

	/* ---------- Scan list of custom fonts */
	OXTEmscriptenCustomFontsLoad();

	/* ---------- Clean up arguments & environment */
	for (int i = 0; i < argc; ++i)
	{
		OXTValueRelease(t_argv[i]);
	}
	OXTMemoryDeleteArray(t_argv);

	for (int i = 0; i < t_envc; ++i)
	{
		OXTValueRelease(t_envp[i]);
	}
	OXTMemoryDeleteArray(t_envp);

	/* ---------- Prepare to enter main loop */
	if (!OXTEngineIsQuitting())
	{
		OXTdispatcher->gethome()->open();
	}

	/* ---------- Main loop */
	while (X_main_loop_iteration());

	/* ---------- Shutdown */
	int t_exit_code = X_close();

	OXTFinalize();

	exit(t_exit_code);
}

/* ================================================================
 * What the page asks of a stack
 * ================================================================ */

/* The page's JavaScript (em-system.js) finds a stack by its name, asks which
 * of its handlers it may call, and calls one. No code of the engine calls
 * these, so they have to be in a file that is in every web engine: the linker
 * takes the others for what the engine uses of them. */

OXTStack* _emscripten_get_stack(void *p_stack_ptr)
{
	OXTStack *t_stacks = OXTdispatcher->getstacks();
	
	OXTStack *t_stack = t_stacks;
	do
	{
		if (t_stack == p_stack_ptr)
			return t_stack;
		
		t_stack = t_stack->next();
	}
	while (t_stack != t_stacks);
	
	return nil;
}

extern "C" OXT_DLLEXPORT_DEF
OXTProperListRef OXTEmscriptenSystemGetJavascriptHandlersOfStack(void *p_stack)
{
	OXTStackHandle t_stack(_emscripten_get_stack(p_stack));

	// Ensure stack pointer is valid
	if (!t_stack.IsValid())
		return OXTValueRetain(kOXTEmptyProperList);
	
	bool t_success = true;
	
	// get javascripthandlers property
	OXTExecValue t_value;
	OXTExecContext ctxt(nil, nil, nil);
	{
		OXTMessagesLocked t_locked;
		t_success = t_stack->getcustomprop(ctxt, t_stack->getdefaultpropsetname(), OXTNAME("cjavascripthandlers"), nil, t_value);
	}
	
	OXTAutoStringRef t_prop_string;
	if (t_success)
	{
		OXTExecTypeConvertAndReleaseAlways(ctxt, t_value.type, &t_value, kOXTExecValueTypeStringRef, &(&t_prop_string));
		t_success = *t_prop_string != nil;
	}

	OXTAutoProperListRef t_list;
	if (t_success)
		t_success = OXTStringSplitByDelimiter(*t_prop_string, kOXTLineEndString, kOXTStringOptionCompareExact, &t_list);
	
	if (!t_success)
		return OXTValueRetain(kOXTEmptyProperList);
	
	return t_list.Take();
}

extern bool OXTEngineConvertToScriptParameters(OXTExecContext& ctxt, OXTProperListRef p_arguments, OXTParameter*& r_script_params);

extern Exec_stat _OXTEngineExecDoDispatch(OXTExecContext &ctxt, int p_handler_type, OXTNameRef p_message, OXTObjectPtr *p_target, OXTParameter *p_parameters);

extern "C" OXT_DLLEXPORT_DEF
OXTValueRef OXTEmscriptenSystemCallStackHandler(void *p_stack, OXTStringRef p_handler, OXTProperListRef p_params)
{
	bool t_success = true;
	
	// Ensure stack pointer is valid
	OXTStackHandle t_stack;
	
	if (t_success)
	{
		t_stack = _emscripten_get_stack(p_stack);
		t_success = t_stack.IsValid();
	}
	
	// Ensure handler is allowed to be called from JavaScript
	if (t_success)
	{
		OXTAutoProperListRef t_handler_list;
		t_handler_list.Give(OXTEmscriptenSystemGetJavascriptHandlersOfStack(p_stack));
		bool t_found = false;
		for (uint32_t i = 0; !t_found && i < OXTProperListGetLength(*t_handler_list); i++)
		{
			OXTStringRef t_handler = static_cast<OXTStringRef>(OXTProperListFetchElementAtIndex(*t_handler_list, i));
			t_found = OXTStringIsEqualTo(t_handler, p_handler, kOXTStringOptionCompareCaseless);
		}
		
		t_success = t_found;
	}
	
	OXTNewAutoNameRef t_handler_name;
	if (t_success)
		t_success = OXTNameCreate(p_handler, &t_handler_name);
	
	OXTExecContext ctxt;
	OXTAutoCustomPointer<OXTParameter, OXTEngineFreeScriptParameters> t_params;
	if (t_success)
		t_success = OXTEngineConvertToScriptParameters(ctxt, p_params, &t_params);

	if (t_success)
	{
		OXTObjectPtr t_stack_obj(t_stack, 0);
		OXTScriptResultClear();
		
		Exec_stat t_stat;
		// try to dispatch handler as message
		t_stat = _OXTEngineExecDoDispatch(ctxt, HT_MESSAGE, *t_handler_name, &t_stack_obj, *t_params);
		t_success = t_stat != ES_ERROR;
		
		if (t_success && t_stat != ES_NORMAL)
		{
			// not handled as message, try as function
			t_stat = _OXTEngineExecDoDispatch(ctxt, HT_FUNCTION, *t_handler_name, &t_stack_obj, *t_params);
			t_success = t_stat != ES_ERROR;
		}
	}
	
	// fetch result (as string)
	OXTAutoValueRef t_result;
	if (t_success)
		t_success = OXTScriptResultCopy(&t_result);
	
	if (!t_success)
		return nil;
	
	return t_result.Take();
}

// Return the named stack, or NULL if not found
extern "C" OXT_DLLEXPORT_DEF
OXTStack *OXTEmscriptenResolveStack(OXTStringRef p_name)
{
	OXTNewAutoNameRef t_name;
	if (!OXTNameCreate(p_name, &t_name))
		return nil;
	
	return OXTdispatcher->findstackname(*t_name);
}
