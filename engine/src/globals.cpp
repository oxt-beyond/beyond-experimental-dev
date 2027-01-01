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
#include "oxtio.h"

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
#include "oxterror.h"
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

#include "scriptflow.h"
#include "globals.h"
#include "hooks.h"
#include "language-host.h"
#include "object-host.h"
#include "card-host.h"
#include "stack-host.h"
#include "control-host.h"
#include "field-host.h"
#include "image-host.h"
#include "player-popups.h"
#include "screen-host.h"
#if defined(_MAC_DESKTOP) || defined(_WINDOWS_DESKTOP)
#include "platform-host.h"
#endif
#include "scriptresult.h"
#include "currentstacks.h"
#include "lockmessages.h"
#include "engine-settings.h"
#include "startup.h"
#include "templateobjects.h"
#include "cursors.h"
#include "dragdrop.h"
#include "inputstate.h"
#include "menukeys.h"
#include "menustate.h"
#include "toolstate.h"
#include "messagepath.h"
#include "closedstacks.h"
#include "callstack.h"
#include "processtable.h"
#include "license.h"
#include "mode.h"
#include "securemode.h"
#include "async.h"
#include "socket.h"
#include "socket_list.h"
#include "oxttheme.h"
#include "oxtssl.h"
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
#include "mblnames.h"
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

static OXTArrayRef OXTenvironmentvariables;

// The main window callback to compute the window to parent root modal dialogs to (if any)

////////////////////////////////////////////////////////////////////////////////



#ifdef _ANDROID_MOBILE
void OXTAndroidCustomFontsInitialize();
void OXTAndroidCustomFontsFinalize();
void OXTAndroidFinalizeBuildInfo();
#endif
	
// Reset all global variables to their on-load defaults. This is required on
// Android, as the shared library the engine is compiled as is not reloaded on
// every app start.
void X_clear_globals(void)
{
	OXTEngineConnectLanguage();
	OXTEngineConnectObjects();
	OXTEngineConnectControls();
	OXTEngineConnectCards();
	OXTEngineConnectStacks();
	OXTEngineConnectFields();
	OXTEngineConnectImages();
#ifdef FEATURE_PLATFORM_PLAYER
	OXTEngineConnectPlayerPopups();
#endif
	OXTEngineConnectScreen();
#if defined(_MAC_DESKTOP) || defined(_WINDOWS_DESKTOP)
	OXTEngineConnectPlatform();
#endif
	OXTReferencedImageRep::SetFetcher(OXTU_fetchurl);
	OXTExternal::SetKinds(OXTExternalCreateV0, OXTExternalCreateV1);
	OXTStartupInitialize();
	OXTSecureModeInitialize();
	OXTPatternsClear();
	IO_set_charset(CHARSET);
	OXTprocesses.Clear();
	OXTsockets.Clear();
	OXTStartupSetClosing(false);
	OXTCallStackInitialize();
	OXTUndoInitialize();
	OXTSelectedObjectsInitialize();
	OXTSelectedObjectsInitializeMove();
	OXTOpenStacksInitialize();
	OXTClosedStacksInitialize();
	OXTMenuKeysInitialize();
	OXTDispatcherInitialize();
	OXTCurrentStacksForgetAll();
	OXTErrorDialogsSetReceiver(nil);
	OXTTemplatesInitialize();
	OXTScreenInitialize();
	
	OXTExitToTop::SetAsked(false);
	OXTErrorDialogsSetLocked(false);
	OXTFastPathsInitialize();
	OXTFrameInitialize();
	OXTMessagesSetLocked(false);
	OXTThemeClear();

	// MW-2013-03-11: [[ Bug 10713 ]] Make sure we reset the regex cache globals to nil.
	// JS-2013-07-01: [[ EnhancedFilter ]] Refactored regex caching mechanism.
	OXTR_clearcache();

    OXTActionsInitialize();
    
    OXTHooksInitialize();

    memset(&OXTlicenseparameters, 0, sizeof(OXTLicenseParameters));
    
    OXTenvironmentvariables = nil;

#ifdef _MOBILE
    OXTSensorInitialize();
    OXTSystemSoundInitialize();
#endif
    
#ifdef _ANDROID_MOBILE
    extern void OXTAndroidMediaPickInitialize();
    // MM-2012-02-22: Initialize up any static variables as Android static vars are preserved between sessions
    OXTAdInitialize();
    OXTNativeControlInitialize();
    OXTAndroidCustomFontsInitialize();
	OXTAndroidMediaPickInitialize();
#endif
	
	
	OXTDateTimeInitialize();
	OXTDateTimeInitializeSettings();
	OXTDebugger::Initialize();
	OXTDebuggingInitialize();
	
	OXTAudioClip::initializeplaying();
	OXTClipboard::InitializeSystemClipboards();
	OXTCompiledExpressionsInitialize();
	OXTField::initializeinuse();
	OXTCursorsInitialize();
	OXTDragDropInitialize();
	OXTEffectsInitialize();
	OXTEngineInitializeSettings();
	OXTFilesInitialize();
	OXTGlobalVariablesInitialize();
	OXTGroup::initializeungrouped();
	OXTHyperCardInitialize();
	OXTImage::initializeinuse();
	OXTInputInitialize();
	OXTInterfaceInitializeSettings();
	OXTLegacyInitialize();
	OXTMenusInitialize();
	OXTMessagePathInitialize();
	OXTMultimediaInitialize();
	OXTNetworkInitialize();
	OXTPasteboardInitialize();
	OXTPlayer::initializeplayers();
	OXTRecentCardsInitialize();
	OXTRedrawInitialize();
	OXTSecurityInitialize();
	OXTToolsInitialize();
}

/* ---------------------------------------------------------------- */

/* Helper function for X_open_environment_variables() */
static bool
X_open_environment_variables_store(OXTArrayRef x_array,
                                   OXTStringRef p_name_str,
                                   OXTStringRef p_value,
                                   bool p_make_global)
{
	OXTNewAutoNameRef t_name;
	if (!OXTNameCreate(p_name_str, &t_name))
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
	OXTValueRef t_current_value;
	if (OXTArrayFetchValue(x_array, true, *t_name, t_current_value))
	{
		return true; /* We already have a value for this variable */
	}

	if (!OXTArrayStoreValue(x_array, true, *t_name, p_value))
	{
		return false;
	}

	// SN-2014-06-12 [[ RefactorServer ]] We don't want to duplicate
	// the environment variables on server, as they have been copied
	// to $_SERVER
#ifndef _SERVER
	/* Create a global variable for the environment variable, but only
	 * if the variable name is a valid token that doesn't start with
	 * "#" or "0".  These rules are to match the way OXTVariable
	 * detects whether a variable proxies an environment variable. */
	unichar_t t_first = OXTStringGetCharAtIndex(p_name_str, 0);
	if (p_make_global &&
	    '#' != t_first &&
	    !isdigit(t_first) &&
	    OXTU_is_token(p_name_str))
	{
		OXTAutoStringRef t_global_str;
		OXTNewAutoNameRef t_global;
		if (!OXTStringFormat(&t_global_str, "$%@", p_name_str))
		{
			return false;
		}
		if (!OXTNameCreate(*t_global_str, &t_global))
		{
			return false;
		}

		OXTVariable *t_var;
		OXTVariable::ensureglobal(*t_global, t_var);
		t_var->setvalueref(p_value);
	}
#endif
	return true;
}

/* Parse environment variables.  All environment variables are placed
 * into the OXTenvironmentvariables global array.  Some environment
 * variables are turned into special "$<name>" global LiveCode
 * variables, but only if they are well-formed (i.e. in the
 * format "name=value"). */
static bool
X_open_environment_variables(OXTStringRef envp[])
{
	if (nil == envp || !OXTModeHasEnvironmentVariables())
	{
		OXTenvironmentvariables = nil;
		return true;
	}

	/* Create the array of raw environment variables */
	OXTAutoArrayRef t_env_array;
	if (!OXTArrayCreateMutable(&t_env_array))
	{
		return false;
	}

	/* Create an list for degenerate environment variables (ones which
	 * are not in the "name=value" format.  These are considered after
	 * all other variables have been processed. */
	/* FIXME use OXTProperListRef */
	OXTAutoArrayRef t_degenerate;
	if (!OXTArrayCreateMutable(&t_degenerate))
	{
		return false;
	}

	for (uint32_t i = 0 ; envp[i] != nil ; i++)
	{
		OXTStringRef t_env_var = envp[i];
		OXTAutoStringRef t_env_namestr;
		OXTNewAutoNameRef t_env_name;
		OXTAutoStringRef t_env_value;
		uindex_t t_equal;

		/* Split the environment variable into name and value.  If the
		 * environment string doesn't contain an '=' character, treat
		 * the whole string as a name, and delay processing. */
		if (OXTStringFirstIndexOfChar(t_env_var, '=', 0,
		                             kOXTStringOptionCompareExact, t_equal))
		{
			if (!OXTStringCopySubstring(t_env_var, OXTRangeMake(0, t_equal),
			                           &t_env_namestr))
			{
				return false;
			}

			if (!OXTStringCopySubstring(t_env_var,
			                           OXTRangeMake(t_equal + 1, UINDEX_MAX),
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
			if (!OXTArrayStoreValueAtIndex(*t_degenerate,
			                              OXTArrayGetCount(*t_degenerate) + 1,
			                              t_env_var))
			{
				return false;
			}
		}
	}

	/* Process degenerate environment variables */
	for (uindex_t i = 1; i <= OXTArrayGetCount(*t_degenerate); ++i)
	{
		OXTValueRef t_env_var;
		if (!OXTArrayFetchValueAtIndex(*t_degenerate, i, t_env_var))
		{
			return false;
		}

		if (!X_open_environment_variables_store(*t_env_array,
		                                        static_cast<OXTStringRef>(t_env_var),
		                                        kOXTEmptyString, false))
		{
			return false;
		}
	}

	return OXTArrayCopy(*t_env_array, OXTenvironmentvariables);
}

/* ---------------------------------------------------------------- */

bool X_open(int argc, OXTStringRef argv[], OXTStringRef envp[])
{
	/* UNCHECKED */ OXTErrorsInitialize();
	/* UNCHECKED */ OXTScriptResultInitialize();

	OXTUrlResultInitialize();
	
	////

	OXTU_init();

	// OXT-Beyond: a Background Workers worker ends with the stack's process,
	// however that ends, from its first moment (async.cpp)
	OXTAsyncEndWithParentIfWorker();
	
	////
    
    // MW-2014-04-15: [[ Bug 12185 ]] Initialize graphics and openssl before anything
    //   that might use them.
    
	// MM-2013-09-03: [[ RefactorGraphics ]] Initialize graphics library.
	OXTGraphicsInitialize();
	
	// MM-2014-02-14: [[ LibOpenSSL 1.0.1e ]] Initialise the openlSSL module.
#ifdef OXTSSL
	InitialiseSSL();
#endif
    
    ////
    
	OXTPatternsInitialize();

	/* UNCHECKED */ OXTGlobalVariablesOpen();

	/* Environment variables */
	if (!X_open_environment_variables(envp))
	{
		return false;
	}

	/* Handle special "MCNOFILES" environment variable */
	if (nil != OXTenvironmentvariables)
	{
		OXTValueRef t_env_value;
		if (OXTArrayFetchValue(OXTenvironmentvariables, true, OXTNAME("MCNOFILES"), t_env_value) &&
		    OXTStringGetCharAtIndex(static_cast<OXTStringRef>(t_env_value), 0) != '0')
		{
			OXTSecureModeRemoveAll();
		}
	}

    // SN-2015-07-17: [[ CommandArguments ]] Initialise the commandName and
    //  commandArguments properties.
    if (!OXTEngineOpenCommandLine(argc, argv))
        return false;
    
    OXTDeletedObjectsSetup();

	OXTTemplatesOpen();
	
    OXTClipboard::OpenSystemClipboards();
	

	OXTDispatcherOpen();
	OXTTooltipInitialize();

	// IM-2014-08-14: [[ Bug 12372 ]] Pixel scale setup needs to happen before the
	// creation of OXTscreen to ensure screen rects are scaled/unscaled as appropriate.
	// IM-2014-01-27: [[ HiDPI ]] Initialize pixel scale settings
	OXTResInitPixelScaling();
	
	if (!OXTScreenOpen(OXTStartupHasUI()))
		return false;

    OXTExecContext ctxt(nil, nil, nil);
	OXTInterfaceInitialize(ctxt);

	// IM-2014-01-27: [[ HiDPI ]] Initialize pixel scale settings
	OXTResInitPixelScaling();
    
    // Set up fonts
	OXTdispatcher -> open();

	OXTTemplatesOpenWithScreen();

	OXTThemeOpen(OXTThemeCreateNative);

    OXTWidgetEventsInitialize();
    
    /* Now that the script engine state has been initialized, we can load all
     * builtin extensions. */
    if (!OXTExtensionInitialize())
    {
        return false;
    }
    
	// MW-2009-07-02: Clear the result as a startup failure will be indicated
	//   there.
	OXTScriptResultClear();
	if (OXTdispatcher->startup() != IO_NORMAL)
		return false;

	return true;
}

int X_close(void)
{
	// OXT-Beyond: from here on the stacks are being taken apart; a signal
	// that comes now must not send them a message (see globals.h)
	OXTStartupSetClosing(true);

    // MW-2012-02-23: [[ FontRefs ]] Finalize the font module.
    OXTFontFinalize();
    
	// MW-2008-01-18: [[ Bug 5711 ]] Make sure we disable the backdrop here otherwise we
	//   get crashiness on Windows due to hiding the backdrop calling WindowProc which
	//   attempts to access stacks that have been deleted...
	if (OXTStartupHasUI())
		OXTscreen -> disablebackdrop();

	OXTOpenStacksCloseAll();
    
    OXTscreen->DoRunloopActions();
    
    /* Finalize all builtin extensions */
    OXTExtensionFinalize();

	OXTSelectedObjectsClear(false);
    OXTUndoForget();
    
	OXTU_play_stop();
	OXTMessagesSetLocked(true);

	// OXT-Beyond: the background jobs (async.cpp) stop here: before the
	// engine's own processes are killed, which ignores the ends of all
	// children from then on, and before the notifications that the jobs'
	// threads post are finalized with the screen. The files that scripts
	// handed over to be written are finished first.
	OXTAsyncFinalize();

	OXTS_killall();

    // Flush all engine clipboards to the system clipboards
    OXTClipboard::FlushSystemClipboards();

	OXTTooltipFinalize();

	// OXT-Beyond: after the stacks have closed, whose closeStack handlers may
	// use the iconMenu and the rest of what this frees
	OXTExecContext ctxt(nil, nil, nil);
	OXTInterfaceFinalize(ctxt);

	OXTFilesCloseAll();
	OXTprocesses.Clear();
	OXTSocketsDeleteAll();

	OXTGroup::deleteungrouped();

	OXTDispatcherClose();

	OXTTemplatesClose();

	OXTImage::shutdown();

#ifndef _LINUX_DESKTOP
	OXTScreenClose();
#endif

	OXTClosedStacksFinalize();
    
    OXTModeFinalize();
    
    // OXT-Beyond: the menus of the buttons that were deleted take themselves out of the
    // dispatcher's list, so it goes after them, and before the pool that it counts in
    OXTDeletedObjectsDrainAll();
    OXTDispatcherDelete();
    OXTDeletedObjectsTeardown();
    
    // This must be done *after* draining the deleted objects pool, as it is
    // used in stack destructors
    OXTRecentCardsFinalize();
    // So must these: what was selected takes itself out of the one, and the items
    // of a menu their shortcuts out of the other
    OXTSelectedObjectsFinalize();
    OXTOpenStacksFinalize();
	OXTMenuKeysFinalize();
    
	// Temporary workaround for a crash
    //OXTS_close(IO_stdin);
	//OXTS_close(IO_stdout);
	//OXTS_close(IO_stderr);

	OXTScriptResultFinalize();
	OXTPatternsFinalize();
	OXTUrlResultFinalize();
	OXTHyperCardFinalize();

	OXTMessagePathFinalize();
	OXTDebugger::Finalize();
	OXTGlobalVariablesFinalize();

	// JS-2013-06-21: [[ EnhancedFilter ]] refactored regex caching mechanism
    OXTR_clearcache();

	OXTErrorsFinalize();

    OXTClipboard::CloseSystemClipboards();

	OXTFilesFinalize();
	OXTLegacyFinalize();
	OXTNetworkFinalize();
	OXTSecurityFinalize();
	
	OXTPrintingFinalize();
	
    OXTWidgetEventsFinalize();
    
#if defined(OXTSSL) && !defined(_MOBILE)
	ShutdownSSL();
#endif

#if defined(_MOBILE)
    // SN-2015-02-24: [[ Merge 6.7.4-rc-1 ]] Need to clean-up the completed
    //  purchase list
    extern void OXTPurchaseClearPurchaseList();
    
    OXTPurchaseClearPurchaseList();
#endif

	OXTS_shutdown();
	OXTUndoFinalize();
	OXTEffectsFinalize();

	OXTThemeClose();

	OXTValueRelease(OXTenvironmentvariables);
	OXTenvironmentvariables = nil;

    // SN-2015-07-17: [[ CommandArguments ]] Clean up the memory
    OXTEngineCloseCommandLine();

	// Cleanup the cursors - *before* we close the screen!!
	OXTCursorsFinalize();

#ifdef _LINUX_DESKTOP
	// VALGRIND: Still causing a single invalid memory
	OXTScreenClose();
#endif

	OXTScreenDelete();

	OXTExternal::Cleanup();

	// Cleanup the OXTlicenseparameters block
    OXTValueRelease(OXTlicenseparameters . license_token);
    OXTValueRelease(OXTlicenseparameters . license_name);
    OXTValueRelease(OXTlicenseparameters . license_organization);
	OXTValueRelease(OXTlicenseparameters . addons);

	// Cleanup the parentscript stuff
	OXTParentScript::Cleanup();
	
	// Finalize the event queue
	OXTEventQueueFinalize();
	
	// MW-2012-02-23: [[ LogFonts ]] Finalize the font table module.
	OXTLogicalFontTableFinalize();
	
	// MM-2013-09-03: [[ RefactorGraphics ]] Initialize graphics library.
	OXTGraphicsFinalize();

#ifdef _ANDROID_MOBILE
    // MM-2012-02-22: Clean up any static variables as Android static vars are preserved between sessions
    OXTAdFinalize();
    OXTNativeControlFinalize();
    OXTSensorFinalize();
    OXTAndroidFinalizeBuildInfo();
    OXTAndroidCustomFontsFinalize();
	OXTSystemSoundFinalize();
	OXTMobileNamesFinalize();
#endif
	
	
	OXTDateTimeFinalize();
	
	OXTU_finalize_names();
	
    OXTStringsFinalize();
    
    OXTStartupFinalize();
    
    OXTDebuggingFinalize();
    
	return OXTEngineGetExitStatus();
}
