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
#include "mcio.h"

#include "undolst.h"
#include "sellst.h"
#include "stacklst.h"
#include "dispatch.h"
#include "hndlrlst.h"
#include "cardlst.h"
#include "clipboard.h"

#include "stack.h"
#include "tooltip.h"
#include "aclip.h"
#include "vclip.h"
#include "group.h"
#include "card.h"
#include "button.h"
#include "graphic.h"
#include "eps.h"
#include "scrolbar.h"
#include "player.h"
#include "image.h"
#include "field.h"
#include "mcerror.h"
#include "util.h"
#include "date.h"
#include "hc.h"
#include "external.h"
#include "parentscript.h"
#include "osspec.h"
#include "variable.h"
#include "widget.h"

#include "printer.h"

#include "regex.h"
#include "debug.h"
#include "visual.h"
#include "font.h"

#include "globals.h"
#include "engine-settings.h"
#include "startup.h"
#include "templateobjects.h"
#include "cursors.h"
#include "dragdrop.h"
#include "inputstate.h"
#include "menustate.h"
#include "toolstate.h"
#include "messagepath.h"
#include "callstack.h"
#include "processtable.h"
#include "license.h"
#include "mode.h"
#include "securemode.h"
#include "async.h"
#include "socket.h"
#include "socket_list.h"
#include "mctheme.h"
#include "mcssl.h"
#include "stacksecurity.h"
#include "resolution.h"
#include "redraw.h"

#include "date.h"
#include "stacktile.h"

#include "widget-events.h"

#define HOLD_SIZE1 65535
#define HOLD_SIZE2 16384

#ifdef TARGET_PLATFORM_MACOS_X
//#include <Foundation/NSAutoreleasePool.h>
#endif

#ifdef _ANDROID_MOBILE
#include "mblad.h"
#include "mblcontrol.h"
#endif

#ifdef _MOBILE
#include "mblsyntax.h"
#include "mblsensor.h"
#endif

#include "exec.h"
#include "chunk.h"
#include "operator.h"
#include "urlresult.h"

////////////////////////////////////////////////////////////////////////////////


uint2 MCsiguser1;
uint2 MCsiguser2;
int4 MCshellfd = -1;

Boolean MCswapbytes;

MCUndolist *MCundos;
MCSellist *MCselected;
MCStacklist *MCstacks;
MCStacklist *MCtodestroy;
MCDispatch *MCdispatcher;
MCStackHandle MCtopstackptr;
MCStackHandle MCdefaultstackptr;
MCStackHandle MCstaticdefaultstackptr;
MCStackHandle MCfocusedstackptr;
MCCardHandle MCdynamiccard;
Boolean MCdynamicpath;
MCObjectHandle MCerrorptr;
MCObjectHandle MCerrorlockptr;
MCObjectPartHandle MCtargetptr;

MCTooltipHandle MCtooltip;

MCUIDC *MCscreen;

Boolean MCalarm;

MCError *MCperror;
MCError *MCeerror;
MCVariable *MCglobals;
MCVariable *MCmb;
MCVariable *MCeach;

MCVariable *MCresult;
MCExecResultMode MCresultmode;
Boolean MCexitall;
#ifdef FEATURE_PLATFORM_RECORDER
MCPlatformSoundRecorderRef MCrecorder;
#endif

MCSemaphore MCtrylock;
MCSemaphore MCerrorlock;
Boolean MClockerrors;
bool MCfastpaths = true;
Boolean MClockmessages;
MCString MCtruemcstring;
MCString MCfalsemcstring;
MCString MCnullmcstring;

IO_handle IO_stdin;
IO_handle IO_stdout;
IO_handle IO_stderr;

MCLocaleRef kMCBasicLocale = nil;
MCLocaleRef kMCSystemLocale = nil;

static MCArrayRef MCenvironmentvariables;

static MCHook *MChooks = nil;

// The main window callback to compute the window to parent root modal dialogs to (if any)

// OXT-Beyond: whether X_close has started (X_is_closing)
static bool s_closing = false;

////////////////////////////////////////////////////////////////////////////////

extern MCUIDC *MCCreateScreenDC(void);
extern void MCU_finalize_names();


#ifdef _ANDROID_MOBILE
void MCAndroidCustomFontsInitialize();
void MCAndroidCustomFontsFinalize();
void MCAndroidFinalizeBuildInfo();
#endif
	
// Reset all global variables to their on-load defaults. This is required on
// Android, as the shared library the engine is compiled as is not reloaded on
// every app start.
void X_clear_globals(void)
{
	MCStartupInitialize();
	MCSecureModeInitialize();
	MCsiguser1 = 0;
	MCsiguser2 = 0;
	MCshellfd = -1;
	MCPatternsClear();
	MCswapbytes = False;
	IO_set_charset(CHARSET);
	MCprocesses.Clear();
	MCsockets.Clear();
	s_closing = false;
	MCCallStackInitialize();
	MCundos = nil;
	MCselected = nil;
	MCstacks = nil;
    MCtodestroy = nil;
	MCdispatcher = nil;
	MCtopstackptr = nil;
	MCdefaultstackptr = nil;
	MCstaticdefaultstackptr = nil;
	MCfocusedstackptr = nil;
	MCdynamiccard = nil;
	MCdynamicpath = False;
	MCerrorptr = nil;
	MCerrorlockptr = nil;
	MCtargetptr = nullptr;
	MCTemplatesInitialize();
	MCtooltip = nil;
	MCscreen = nil;
	MCalarm = False;
	MCperror = nil;
	MCeerror = nil;
	MCglobals = nil;
	MCmb = nil;
	MCeach = nil;
	
	MCresult = nil;
	MCexitall = False;
#ifdef FEATURE_PLATFORM_RECORDER
    MCrecorder = nil;
#endif
    

    MCtrylock = MCSemaphore("try");
    MCerrorlock = MCSemaphore("error");
	MClockerrors = False;
	// OXT-Beyond: the compile step's fast paths (globals.h), read once, as
	// the engine starts, so that every script of a run is compiled alike.
	{
		const char *t_fast_paths = getenv("OXT_FAST_PATHS");
		MCfastpaths = t_fast_paths == nullptr || strcmp(t_fast_paths, "0") != 0;
	}
	MClockmessages = False;
	MCThemeClear();

	MCtruemcstring = MCtruestring;
	MCfalsemcstring = MCfalsestring;
	MCnullmcstring = NULL;

	// MW-2013-03-11: [[ Bug 10713 ]] Make sure we reset the regex cache globals to nil.
	// JS-2013-07-01: [[ EnhancedFilter ]] Refactored regex caching mechanism.
	MCR_clearcache();

    MCActionsInitialize();
    
    MChooks = nil;

    memset(&MClicenseparameters, 0, sizeof(MCLicenseParameters));
    
    MCenvironmentvariables = nil;

#ifdef _MOBILE
    MCSensorInitialize();
    MCSystemSoundInitialize();
#endif
    
#ifdef _ANDROID_MOBILE
    extern void MCAndroidMediaPickInitialize();
    // MM-2012-02-22: Initialize up any static variables as Android static vars are preserved between sessions
    MCAdInitialize();
    MCNativeControlInitialize();
    MCAndroidCustomFontsInitialize();
	MCAndroidMediaPickInitialize();
#endif
	
	
	MCDateTimeInitialize();
	MCDateTimeInitializeSettings();
	
	MCAudioClip::initializeplaying();
	MCClipboard::InitializeSystemClipboards();
	MCCompiledExpressionsInitialize();
	MCField::initializeinuse();
	MCCursorsInitialize();
	MCDragDropInitialize();
	MCEffectsInitialize();
	MCEngineInitializeSettings();
	MCFilesInitialize();
	MCGroup::initializeungrouped();
	MCHyperCardInitialize();
	MCImage::initializeinuse();
	MCInputInitialize();
	MCInterfaceInitializeSettings();
	MCLegacyInitialize();
	MCMenusInitialize();
	MCMessagePathInitialize();
	MCMultimediaInitialize();
	MCNetworkInitialize();
	MCPasteboardInitialize();
	MCPlayer::initializeplayers();
	MCRecentCardsInitialize();
	MCRedrawInitialize();
	MCSecurityInitialize();
	MCToolsInitialize();
    
    MClogmessage = MCNAME("log");
}

/* ---------------------------------------------------------------- */

/* Helper function for X_open_environment_variables() */
static bool
X_open_environment_variables_store(MCArrayRef x_array,
                                   MCStringRef p_name_str,
                                   MCStringRef p_value,
                                   bool p_make_global)
{
	MCNewAutoNameRef t_name;
	if (!MCNameCreate(p_name_str, &t_name))
	{
		return false;
	}

	/* Store the environment variable in the array of
	 * environment variables.  Note that if there are
	 * duplicates, we always use the *first* value found in
	 * the environment.  This matches the behaviour of most
	 * shells. See also bug 13622.
	 *
	 * The global array of environment variables is *case
	 * sensitive*, because "path" and "PATH" are distinct.
	 */
	MCValueRef t_current_value;
	if (MCArrayFetchValue(x_array, true, *t_name, t_current_value))
	{
		return true; /* We already have a value for this variable */
	}

	if (!MCArrayStoreValue(x_array, true, *t_name, p_value))
	{
		return false;
	}

	// SN-2014-06-12 [[ RefactorServer ]] We don't want to duplicate
	// the environment variables on server, as they have been copied
	// to $_SERVER
#ifndef _SERVER
	/* Create a global variable for the environment variable, but only
	 * if the variable name is a valid token that doesn't start with
	 * "#" or "0".  These rules are to match the way MCVariable
	 * detects whether a variable proxies an environment variable. */
	unichar_t t_first = MCStringGetCharAtIndex(p_name_str, 0);
	if (p_make_global &&
	    '#' != t_first &&
	    !isdigit(t_first) &&
	    MCU_is_token(p_name_str))
	{
		MCAutoStringRef t_global_str;
		MCNewAutoNameRef t_global;
		if (!MCStringFormat(&t_global_str, "$%@", p_name_str))
		{
			return false;
		}
		if (!MCNameCreate(*t_global_str, &t_global))
		{
			return false;
		}

		MCVariable *t_var;
		MCVariable::ensureglobal(*t_global, t_var);
		t_var->setvalueref(p_value);
	}
#endif
	return true;
}

/* Parse environment variables.  All environment variables are placed
 * into the MCenvironmentvariables global array.  Some environment
 * variables are turned into special "$<name>" global LiveCode
 * variables, but only if they are well-formed (i.e. in the
 * format "name=value"). */
static bool
X_open_environment_variables(MCStringRef envp[])
{
	if (nil == envp || !MCModeHasEnvironmentVariables())
	{
		MCenvironmentvariables = nil;
		return true;
	}

	/* Create the array of raw environment variables */
	MCAutoArrayRef t_env_array;
	if (!MCArrayCreateMutable(&t_env_array))
	{
		return false;
	}

	/* Create an list for degenerate environment variables (ones which
	 * are not in the "name=value" format.  These are considered after
	 * all other variables have been processed. */
	/* FIXME use MCProperListRef */
	MCAutoArrayRef t_degenerate;
	if (!MCArrayCreateMutable(&t_degenerate))
	{
		return false;
	}

	for (uint32_t i = 0 ; envp[i] != nil ; i++)
	{
		MCStringRef t_env_var = envp[i];
		MCAutoStringRef t_env_namestr;
		MCNewAutoNameRef t_env_name;
		MCAutoStringRef t_env_value;
		uindex_t t_equal;

		/* Split the environment variable into name and value.  If the
		 * environment string doesn't contain an '=' character, treat
		 * the whole string as a name, and delay processing. */
		if (MCStringFirstIndexOfChar(t_env_var, '=', 0,
		                             kMCStringOptionCompareExact, t_equal))
		{
			if (!MCStringCopySubstring(t_env_var, MCRangeMake(0, t_equal),
			                           &t_env_namestr))
			{
				return false;
			}

			if (!MCStringCopySubstring(t_env_var,
			                           MCRangeMake(t_equal + 1, UINDEX_MAX),
			                           &t_env_value))
			{
				return false;
			}

			if (!X_open_environment_variables_store(*t_env_array,
			                                        *t_env_namestr,
			                                        *t_env_value,
			                                        true))
			{
				return false;
			}
		}
		else
		{
			/* Delay for processing later. */
			if (!MCArrayStoreValueAtIndex(*t_degenerate,
			                              MCArrayGetCount(*t_degenerate) + 1,
			                              t_env_var))
			{
				return false;
			}
		}
	}

	/* Process degenerate environment variables */
	for (uindex_t i = 1; i <= MCArrayGetCount(*t_degenerate); ++i)
	{
		MCValueRef t_env_var;
		if (!MCArrayFetchValueAtIndex(*t_degenerate, i, t_env_var))
		{
			return false;
		}

		if (!X_open_environment_variables_store(*t_env_array,
		                                        static_cast<MCStringRef>(t_env_var),
		                                        kMCEmptyString, false))
		{
			return false;
		}
	}

	return MCArrayCopy(*t_env_array, MCenvironmentvariables);
}

/* ---------------------------------------------------------------- */

bool X_open(int argc, MCStringRef argv[], MCStringRef envp[])
{
	MCperror = new (nothrow) MCError();
	MCeerror = new (nothrow) MCError();
	/* UNCHECKED */ MCVariable::createwithname(MCNAME("MCresult"), MCresult);
    MCresultmode = kMCExecResultModeReturn;

	MCUrlResultInitialize();
	
	////

	MCU_init();

	// OXT-Beyond: a Background Workers worker ends with the stack's process,
	// however that ends, from its first moment (async.cpp)
	MCAsyncEndWithParentIfWorker();
	
	////
    
    // MW-2014-04-15: [[ Bug 12185 ]] Initialize graphics and openssl before anything
    //   that might use them.
    
	// MM-2013-09-03: [[ RefactorGraphics ]] Initialize graphics library.
	MCGraphicsInitialize();
	
	// MM-2014-02-14: [[ LibOpenSSL 1.0.1e ]] Initialise the openlSSL module.
#ifdef MCSSL
	InitialiseSSL();
#endif
    
    ////
    
	MCPatternsInitialize();

	/* UNCHECKED */ MCVariable::ensureglobal(MCN_msg, MCmb);
	MCmb -> setmsg();

	/* UNCHECKED */ MCVariable::ensureglobal(MCN_each, MCeach);

	/* Environment variables */
	if (!X_open_environment_variables(envp))
	{
		return false;
	}

	/* Handle special "MCNOFILES" environment variable */
	if (nil != MCenvironmentvariables)
	{
		MCValueRef t_env_value;
		if (MCArrayFetchValue(MCenvironmentvariables, true, MCNAME("MCNOFILES"), t_env_value) &&
		    MCStringGetCharAtIndex(static_cast<MCStringRef>(t_env_value), 0) != '0')
		{
			MCSecureModeRemoveAll();
		}
	}

    // SN-2015-07-17: [[ CommandArguments ]] Initialise the commandName and
    //  commandArguments properties.
    if (!MCEngineOpenCommandLine(argc, argv))
        return false;
    
    MCDeletedObjectsSetup();

	MCTemplatesOpen();
	
	MCtooltip = new (nothrow) MCTooltip;

    MCClipboard::OpenSystemClipboards();
	
	MCundos = new (nothrow) MCUndolist;
	MCselected = new (nothrow) MCSellist;
	MCstacks = new (nothrow) MCStacklist(true);
	// IM-2016-11-22: [[ Bug 18852 ]] Changes to MCtodestroy shouldn't affect MCtopstack
    MCtodestroy = new (nothrow) MCStacklist(false);

	MCdispatcher = new (nothrow) MCDispatch;
    MCdispatcher -> add_transient_stack(MCtooltip);

	// IM-2014-08-14: [[ Bug 12372 ]] Pixel scale setup needs to happen before the
	// creation of MCscreen to ensure screen rects are scaled/unscaled as appropriate.
	// IM-2014-01-27: [[ HiDPI ]] Initialize pixel scale settings
	MCResInitPixelScaling();
	
	if (!MCStartupHasUI())
		MCscreen = new (nothrow) MCUIDC;
	else
	{
		MCscreen = MCCreateScreenDC();
				
		if (!MCscreen->open())
			return false;
	}

    MCExecContext ctxt(nil, nil, nil);
	MCInterfaceInitialize(ctxt);

	// IM-2014-01-27: [[ HiDPI ]] Initialize pixel scale settings
	MCResInitPixelScaling();
    
    // Set up fonts
	MCdispatcher -> open();

	MCTemplatesOpenWithScreen();

	MCThemeOpen();

    MCwidgeteventmanager = new (nothrow) MCWidgetEventManager;
    
    /* Now that the script engine state has been initialized, we can load all
     * builtin extensions. */
    if (!MCExtensionInitialize())
    {
        return false;
    }
    
	// MW-2009-07-02: Clear the result as a startup failure will be indicated
	//   there.
	MCresult -> clear();
	if (MCdispatcher->startup() != IO_NORMAL)
		return false;

	return true;
}

bool X_is_closing(void)
{
	return s_closing;
}

int X_close(void)
{
	// OXT-Beyond: from here on the stacks are being taken apart; a signal
	// that comes now must not send them a message (see globals.h)
	s_closing = true;

    // MW-2012-02-23: [[ FontRefs ]] Finalize the font module.
    MCFontFinalize();
    
	// MW-2008-01-18: [[ Bug 5711 ]] Make sure we disable the backdrop here otherwise we
	//   get crashiness on Windows due to hiding the backdrop calling WindowProc which
	//   attempts to access stacks that have been deleted...
	if (MCStartupHasUI())
		MCscreen -> disablebackdrop();

	MCstacks->closeall();
    
    MCscreen->DoRunloopActions();
    
    /* Finalize all builtin extensions */
    MCExtensionFinalize();

	MCselected->clear(False);
    MCundos->freestate();
    
	MCU_play_stop();
#ifdef FEATURE_PLATFORM_RECORDER
    if (MCrecorder != nil)
    {
        MCPlatformSoundRecorderStop(MCrecorder);
        MCPlatformSoundRecorderRelease(MCrecorder);
    }
#endif
	MClockmessages = True;

	// OXT-Beyond: the background jobs (async.cpp) stop here: before the
	// engine's own processes are killed, which ignores the ends of all
	// children from then on, and before the notifications that the jobs'
	// threads post are finalized with the screen. The files that scripts
	// handed over to be written are finished first.
	MCAsyncFinalize();

	MCS_killall();

    // Flush all engine clipboards to the system clipboards
    MCClipboard::FlushSystemClipboards();

    MCdispatcher -> remove_transient_stack(MCtooltip);
	delete MCtooltip;
	MCtooltip = nil;

	// OXT-Beyond: after the stacks have closed, whose closeStack handlers may
	// use the iconMenu and the rest of what this frees
	MCExecContext ctxt(nil, nil, nil);
	MCInterfaceFinalize(ctxt);

	MCFilesCloseAll();
	MCprocesses.Clear();
	MCSocketsDeleteAll();

	MCGroup::deleteungrouped();

	// MW-2012-02-14: [[ FontRefs ]] Close the dispatcher before deleting it.
	MCdispatcher -> close();
	delete MCdispatcher;

	MCTemplatesClose();

	MCImage::shutdown();

#ifndef _LINUX_DESKTOP
	MCscreen->close(True);
#endif

    delete MCtodestroy;
    
    MCModeFinalize();
    
    MCDeletedObjectsTeardown();
    
    // This must be done *after* draining the deleted objects pool, as it is
    // used in stack destructors
    MCRecentCardsFinalize();
    // So must these: what was selected takes itself out of the one, and the items
    // of a menu their shortcuts out of the other
    delete MCselected;
    delete MCstacks;
    MCstacks = nil;
    
	// Temporary workaround for a crash
    //MCS_close(IO_stdin);
	//MCS_close(IO_stdout);
	//MCS_close(IO_stderr);

	MCPatternsFinalize();
	delete MCresult;
	MCUrlResultFinalize();
	MCHyperCardFinalize();

	MCMessagePathFinalize();
	MCB_clearwatches();
	MCB_clearbreaks(nil);
	while (MCglobals != NULL)
	{
		MCVariable *tvar = MCglobals;
		MCglobals = MCglobals->getnext();
		delete tvar;
	}

	// JS-2013-06-21: [[ EnhancedFilter ]] refactored regex caching mechanism
    MCR_clearcache();

	delete MCperror;
	delete MCeerror;

    MCClipboard::CloseSystemClipboards();

	MCFilesFinalize();
	MCLegacyFinalize();
	MCNetworkFinalize();
	MCSecurityFinalize();
	
	MCPrintingFinalize();
	
    delete MCwidgeteventmanager;
    
#if defined(MCSSL) && !defined(_MOBILE)
	ShutdownSSL();
#endif

#if defined(_MOBILE)
    // SN-2015-02-24: [[ Merge 6.7.4-rc-1 ]] Need to clean-up the completed
    //  purchase list
    extern void MCPurchaseClearPurchaseList();
    
    MCPurchaseClearPurchaseList();
#endif

	MCS_shutdown();
	delete MCundos;
	MCEffectsFinalize();

	MCThemeClose();

	MCValueRelease(MCenvironmentvariables);
	MCenvironmentvariables = nil;

    // SN-2015-07-17: [[ CommandArguments ]] Clean up the memory
    MCEngineCloseCommandLine();

	// Cleanup the cursors - *before* we close the screen!!
	if (MCModeMakeLocalWindows())
		MCCursorsFinalize();

#ifdef _LINUX_DESKTOP
	// VALGRIND: Still causing a single invalid memory
	MCscreen->close(True);
#endif

	delete MCscreen;

	MCExternal::Cleanup();

	// Cleanup the MClicenseparameters block
    MCValueRelease(MClicenseparameters . license_token);
    MCValueRelease(MClicenseparameters . license_name);
    MCValueRelease(MClicenseparameters . license_organization);
	MCValueRelease(MClicenseparameters . addons);

	// Cleanup the parentscript stuff
	MCParentScript::Cleanup();
	
	// Finalize the event queue
	MCEventQueueFinalize();
	
	// MW-2012-02-23: [[ LogFonts ]] Finalize the font table module.
	MCLogicalFontTableFinalize();
	
	// MM-2013-09-03: [[ RefactorGraphics ]] Initialize graphics library.
	MCGraphicsFinalize();

#ifdef _ANDROID_MOBILE
    // MM-2012-02-22: Clean up any static variables as Android static vars are preserved between sessions
    MCAdFinalize();
    MCNativeControlFinalize();
    MCSensorFinalize();
    MCAndroidFinalizeBuildInfo();
    MCAndroidCustomFontsFinalize();
	MCSystemSoundFinalize();
#endif
	
	
	MCDateTimeFinalize();
	
	MCU_finalize_names();
	
    if (kMCSystemLocale != nil)
        MCLocaleRelease(kMCSystemLocale);
    if (kMCBasicLocale != nil)
        MCLocaleRelease(kMCBasicLocale);
    
    MCStartupFinalize();
    
    MCValueRelease(MClogmessage);
    
	return MCEngineGetExitStatus();
}

////////////////////////////////////////////////////////////////////////////////

uint32_t MCActionsRequired::s_mask = 0;

void MCActionsInitialize(void)
{
    MCActionsRequired::s_mask = 0;
}

void MCActionsDoRunSome(uint32_t p_mask)
{
    uint32_t t_actions;
    t_actions = MCActionsRequired::s_mask & p_mask;
    
    if ((t_actions & kMCActionsDrainDeletedObjects) != 0)
    {
        MCActionsRequired::s_mask &= ~kMCActionsDrainDeletedObjects;
        MCDeletedObjectsDoDrain();
    }
    
    if ((t_actions & kMCActionsUpdateScreen) != 0)
    {
        MCActionsRequired::s_mask &= ~kMCActionsUpdateScreen;
        MCRedrawDoUpdateScreen();
    }

#if defined(_LINUX_DESKTOP) || defined(_LINUX_SERVER)
    // (last: it can end the engine)
    if ((t_actions & kMCActionsAnswerEndSignal) != 0)
    {
        MCActionsRequired::s_mask &= ~kMCActionsAnswerEndSignal;
        MCS_answerendsignalafterstatement();
    }
#endif
}

////////////////////////////////////////////////////////////////////////////////

struct MCHook
{
    MCHook *next;
    MCHookType type;
    void *descriptor;
};

bool MCHookRegister(MCHookType p_type, void *p_descriptor)
{
    MCHook *t_hook;
    if (!MCMemoryNew(t_hook))
        return false;
    
    t_hook -> next = MChooks;
    t_hook -> type = p_type;
    t_hook -> descriptor = p_descriptor;
    
    MChooks = t_hook;
    
    return true;
}

void MCHookUnregister(MCHookType p_type, void *p_descriptor)
{
    MCHook *t_hook, *t_previous;
    for(t_previous = nil, t_hook = MChooks; t_hook != nil; t_previous = t_hook, t_hook = t_hook -> next)
        if (t_hook -> type == p_type &&
            t_hook -> descriptor == p_descriptor)
            break;
    
    if (t_hook != nil)
    {
        if (t_previous != nil)
            t_previous -> next = t_hook -> next;
        else
            MChooks = t_hook -> next;
        
        MCMemoryDelete(t_hook);
    }
}

bool MCHookForEach(MCHookType p_type, MCHookForEachCallback p_callback, void *p_context)
{
    for(MCHook *t_hook = MChooks; t_hook != nil; t_hook = t_hook -> next)
        if (t_hook -> type == p_type)
            if (p_callback(p_context, t_hook -> descriptor))
                return true;
    
    return false;
}

////////////////////////////////////////////////////////////////////////////////

struct __MCIsGlobalHandlerContext
{
    MCNameRef name;
};

static bool __MCIsGlobalHandlerCallback(void *p_context, void *p_descriptor)
{
    __MCIsGlobalHandlerContext *ctxt;
    ctxt = (__MCIsGlobalHandlerContext *)p_context;
    
    MCHookGlobalHandlersDescriptor *t_desc;
    t_desc = (MCHookGlobalHandlersDescriptor *)p_descriptor;
    
    return t_desc -> can_handle(ctxt -> name);
}

bool MCIsGlobalHandler(MCNameRef message)
{
    __MCIsGlobalHandlerContext ctxt;
    ctxt . name = message;
    return MCHookForEach(kMCHookGlobalHandlers, __MCIsGlobalHandlerCallback, &ctxt);
}

//////////

struct __MCRunGlobalHandlerContext
{
    MCNameRef name;
    MCParameter *parameters;
    Exec_stat *result;
};

static bool __MCRunGlobalHandlerCallback(void *p_context, void *p_descriptor)
{
    __MCRunGlobalHandlerContext *ctxt;
    ctxt = (__MCRunGlobalHandlerContext *)p_context;
    
    MCHookGlobalHandlersDescriptor *t_desc;
    t_desc = (MCHookGlobalHandlersDescriptor *)p_descriptor;
 
    return t_desc -> handle(ctxt -> name, ctxt -> parameters, *(ctxt -> result));
}

bool MCRunGlobalHandler(MCNameRef message, MCParameter *parameters, Exec_stat& r_result)
{
    __MCRunGlobalHandlerContext ctxt;
    ctxt . name = message;
    ctxt . parameters = parameters;
    ctxt . result = &r_result;
    return MCHookForEach(kMCHookGlobalHandlers, __MCRunGlobalHandlerCallback, &ctxt);
}

////////////////////////////////////////////////////////////////////////////////

struct __MCLookupNativeControlContext
{
    MCStringRef name;
    intenum_t *type;
};

static bool __MCLookupNativeControlTypeCallback(void *p_context, void *p_descriptor)
{
    __MCLookupNativeControlContext *ctxt;
    ctxt = (__MCLookupNativeControlContext *)p_context;
    
    MCHookNativeControlsDescriptor *t_desc;
    t_desc = (MCHookNativeControlsDescriptor *)p_descriptor;
    
    return t_desc -> lookup_type(ctxt -> name, *(ctxt -> type));
}

bool MCLookupNativeControlType(MCStringRef p_name, intenum_t& r_type)
{
    __MCLookupNativeControlContext ctxt;
    ctxt . name = p_name;
    ctxt . type = &r_type;
    return MCHookForEach(kMCHookNativeControls, __MCLookupNativeControlTypeCallback, &ctxt);
}

////

static bool __MCLookupNativeControlPropertyCallback(void *p_context, void *p_descriptor)
{
    __MCLookupNativeControlContext *ctxt;
    ctxt = (__MCLookupNativeControlContext *)p_context;
    
    MCHookNativeControlsDescriptor *t_desc;
    t_desc = (MCHookNativeControlsDescriptor *)p_descriptor;
    
    return t_desc -> lookup_property(ctxt -> name, *(ctxt -> type));
}

bool MCLookupNativeControlProperty(MCStringRef p_name, intenum_t& r_type)
{
    __MCLookupNativeControlContext ctxt;
    ctxt . name = p_name;
    ctxt . type = &r_type;
    return MCHookForEach(kMCHookNativeControls, __MCLookupNativeControlPropertyCallback, &ctxt);
}

////

static bool __MCLookupNativeControlActionCallback(void *p_context, void *p_descriptor)
{
    __MCLookupNativeControlContext *ctxt;
    ctxt = (__MCLookupNativeControlContext *)p_context;
    
    MCHookNativeControlsDescriptor *t_desc;
    t_desc = (MCHookNativeControlsDescriptor *)p_descriptor;
    
    return t_desc -> lookup_action(ctxt -> name, *(ctxt -> type));
}

bool MCLookupNativeControlAction(MCStringRef p_name, intenum_t& r_type)
{
    __MCLookupNativeControlContext ctxt;
    ctxt . name = p_name;
    ctxt . type = &r_type;
    return MCHookForEach(kMCHookNativeControls, __MCLookupNativeControlActionCallback, &ctxt);
}

////

struct __MCCreateNativeControlContext
{
    intenum_t type;
    void **control;
};

static bool __MCCreateNativeControlCallback(void *p_context, void *p_descriptor)
{
    __MCCreateNativeControlContext *ctxt;
    ctxt = (__MCCreateNativeControlContext *)p_context;
    
    MCHookNativeControlsDescriptor *t_desc;
    t_desc = (MCHookNativeControlsDescriptor *)p_descriptor;
    
    return t_desc -> create(ctxt -> type, *(ctxt -> control));
}

bool MCCreateNativeControl(intenum_t p_type, void *& r_control)
{
    __MCCreateNativeControlContext ctxt;
    ctxt . type = p_type;
    ctxt . control = &r_control;
    return MCHookForEach(kMCHookNativeControls, __MCCreateNativeControlCallback, &ctxt);
}

////

struct __MCPerformNativeControlActionContext
{
    intenum_t action;
    void *control;
    MCValueRef *arguments;
    uindex_t argument_count;
};

static bool __MCPerformNativeControlActionCallback(void *p_context, void *p_descriptor)
{
    __MCPerformNativeControlActionContext *ctxt;
    ctxt = (__MCPerformNativeControlActionContext *)p_context;
    
    MCHookNativeControlsDescriptor *t_desc;
    t_desc = (MCHookNativeControlsDescriptor *)p_descriptor;
    
    if (t_desc -> action == nil)
        return false;
    
    return t_desc -> action(ctxt -> action, ctxt -> control, ctxt -> arguments, ctxt -> argument_count);
}

bool MCPerformNativeControlAction(intenum_t p_action, void *p_control, MCValueRef *p_arguments, uindex_t p_argument_count)
{
    __MCPerformNativeControlActionContext ctxt;
    ctxt . action = p_action;
    ctxt . control = p_control;
    ctxt . arguments = p_arguments;
    ctxt . argument_count = p_argument_count;
    return MCHookForEach(kMCHookNativeControls, __MCPerformNativeControlActionCallback, &ctxt);
}

////////////////////////////////////////////////////////////////////////////////

// MW-2013-10-08: [[ Bug 11259 ]] Make sure the Linux specific case tables are
//   in a global place so it works for server and desktop.
#if defined(_LINUX_DESKTOP) || defined(_LINUX_SERVER) || defined(__EMSCRIPTEN__)
// MW-2013-10-01: [[ Bug 11160 ]] Use our own lowercasing table (ISO8859-1)
uint1 MClowercasingtable[] =
{
	0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 
	0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f, 
	0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2a, 0x2b, 0x2c, 0x2d, 0x2e, 0x2f, 
	0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f, 
	0x40, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6a, 0x6b, 0x6c, 0x6d, 0x6e, 0x6f, 
	0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7a, 0x5b, 0x5c, 0x5d, 0x5e, 0x5f, 
	0x60, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6a, 0x6b, 0x6c, 0x6d, 0x6e, 0x6f, 
	0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7a, 0x7b, 0x7c, 0x7d, 0x7e, 0x7f, 
	0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8a, 0x8b, 0x8c, 0x8d, 0x8e, 0x8f, 
	0x90, 0x91, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9a, 0x9b, 0x9c, 0x9d, 0x9e, 0x9f, 
	0xa0, 0xa1, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7, 0xa8, 0xa9, 0xaa, 0xab, 0xac, 0xad, 0xae, 0xaf, 
	0xb0, 0xb1, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba, 0xbb, 0xbc, 0xbd, 0xbe, 0xbf, 
	0xe0, 0xe1, 0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xeb, 0xec, 0xed, 0xee, 0xef, 
	0xf0, 0xf1, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xd7, 0xf8, 0xf9, 0xfa, 0xfb, 0xfc, 0xfd, 0xfe, 0xdf, 
	0xe0, 0xe1, 0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xeb, 0xec, 0xed, 0xee, 0xef, 
	0xf0, 0xf1, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8, 0xf9, 0xfa, 0xfb, 0xfc, 0xfd, 0xfe, 0xff, 
};

// MW-2013-10-01: [[ Bug 11160 ]] Use our own uppercasing table (ISO8859-1)
uint1 MCuppercasingtable[] =
{
	0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 
	0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f, 
	0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2a, 0x2b, 0x2c, 0x2d, 0x2e, 0x2f, 
	0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f, 
	0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4a, 0x4b, 0x4c, 0x4d, 0x4e, 0x4f, 
	0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a, 0x5b, 0x5c, 0x5d, 0x5e, 0x5f, 
	0x60, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4a, 0x4b, 0x4c, 0x4d, 0x4e, 0x4f, 
	0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a, 0x7b, 0x7c, 0x7d, 0x7e, 0x7f, 
	0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8a, 0x8b, 0x8c, 0x8d, 0x8e, 0x8f, 
	0x90, 0x91, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9a, 0x9b, 0x9c, 0x9d, 0x9e, 0x9f, 
	0xa0, 0xa1, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7, 0xa8, 0xa9, 0xaa, 0xab, 0xac, 0xad, 0xae, 0xaf, 
	0xb0, 0xb1, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba, 0xbb, 0xbc, 0xbd, 0xbe, 0xbf, 
	0xc0, 0xc1, 0xc2, 0xc3, 0xc4, 0xc5, 0xc6, 0xc7, 0xc8, 0xc9, 0xca, 0xcb, 0xcc, 0xcd, 0xce, 0xcf, 
	0xd0, 0xd1, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8, 0xd9, 0xda, 0xdb, 0xdc, 0xdd, 0xde, 0xdf, 
	0xc0, 0xc1, 0xc2, 0xc3, 0xc4, 0xc5, 0xc6, 0xc7, 0xc8, 0xc9, 0xca, 0xcb, 0xcc, 0xcd, 0xce, 0xcf, 
	0xd0, 0xd1, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xf7, 0xd8, 0xd9, 0xda, 0xdb, 0xdc, 0xdd, 0xde, 0xff, 
};

// MW-2013-10-01: [[ Bug 11160 ]] Use our own ctype table (ISO8859-1)
uint2 MCctypetable[] =
{
	0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0410, 0x0410, 0x0410, 0x0410, 0x0410, 0x0400, 0x0400, 
	0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 
	0x0110, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 
	0x03a8, 0x03a8, 0x03a8, 0x03a8, 0x03a8, 0x03a8, 0x03a8, 0x03a8, 0x03a8, 0x03a8, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 
	0x0340, 0x03a3, 0x03a3, 0x03a3, 0x03a3, 0x03a3, 0x03a3, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 
	0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 
	0x0340, 0x03a5, 0x03a5, 0x03a5, 0x03a5, 0x03a5, 0x03a5, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 
	0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0340, 0x0340, 0x0340, 0x0340, 0x0400, 
	0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 
	0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 0x0400, 
	0x0110, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 
	0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 0x0340, 
	0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 
	0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0340, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0383, 0x0385, 
	0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 
	0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0340, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 0x0385, 
};
#endif

////////////////////////////////////////////////////////////////////////////////
