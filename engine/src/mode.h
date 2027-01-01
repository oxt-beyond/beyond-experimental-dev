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

#ifndef __OXT_MODE__
#define __OXT_MODE__

class OXTStatement;
class OXTExpression;

enum
{
	kOXTModeEnvironmentTypeUnknown,
	kOXTModeEnvironmentTypeEditor,
	kOXTModeEnvironmentTypeDesktop,
	kOXTModeEnvironmentTypeHelper,
	kOXTModeEnvironmentTypeInstaller,
	kOXTModeEnvironmentTypeShell,
	kOXTModeEnvironmentTypeBrowser,
	kOXTModeEnvironmentTypePlayer,
	kOXTModeEnvironmentTypeServer,
	kOXTModeEnvironmentTypeMobile,
    kOXTModeEnvironmentTypeEmbedded,
};


// This hook is used to check if the current mode can save the given stack
// to the given file.
//
// The hook is called by OXTDispatch::savestack and should return IO_NORMAL
// or IO_ERROR depending on whether the check succeeds or not.
//
IO_stat OXTModeCheckSaveStack(OXTStack *stack, const OXTStringRef p_filename);

// This hook is used to work out the appropriate 'environment' string based
// on the mode and various globals.
//
// The hook is called by OXTEnvironment::eval and should return the
// appropriate string constant.
//
OXTNameRef OXTModeGetEnvironment(void);
uint32_t OXTModeGetEnvironmentType(void);


// SN-2015-01-16: [[ Bug 14295 ]] Added mode-specific way to get the resources folder
// This hook is used to work out what is the resource folder on Mac.
// On a standalone built, it is <app>.app/Contents/Resources/_MacOS
// On the other modes, it is 'the filename of this stack'
//
void OXTModeGetResourcesFolder(OXTStringRef &r_resources_folder);

// This hook is used to work out whether the engine has been licensed.
//
// The hook is called by OXTLicensed::eval.
//
bool OXTModeGetLicensed(void);

// This hook is used to determine whether the executable should be $0
// or not.
//
// This hook is called by X_init.
//
bool OXTModeIsExecutableFirstArgument(void);

// This hook is used to determine if we populate the command line name and
// arguments at startup.
//
// This hook is called by X_open.
//
bool OXTModeHasCommandLineArguments(void);

// This hook is used to determine if we populate the environment
// variables at startup.
//
// This hook is called by X_open.
//
bool OXTModeHasEnvironmentVariables(void);

// This hook is used to determine if any stacks on the command-line
// should be opened on startup.
//
// This hook is called by X_init.
//
bool OXTModeShouldLoadStacksOnStartup(void);

// This hook is used to generate the alert message on Windows, should
// initialization fail because of p_reason.
//
// This hook is called by WinMain.
//
void OXTModeGetStartupErrorMessage(OXTStringRef p_reason, OXTStringRef& r_caption, OXTStringRef& r_text);

// This hook is used to determine if a given object can have its
// script set.
//
// This hook is called by OXTObject::setprop (P_SCRIPT)
//
bool OXTModeCanSetObjectScript(uint4 obj_id);

// This hook is used to work out the parameters for the 'relaunch'
// feature, which only Windows has.
//
// This hook is called by send_relaunch (dispatch.cpp)
//
#ifdef FEATURE_RELAUNCH_SUPPORT
bool OXTModeHandleRelaunch(OXTStringRef & r_id);
#endif

// This hook is used to determine if a 'HOME' stack can be loaded.
//
// This hook is called by OXTDispatch::readfile.
//
bool OXTModeCanLoadHome(void);

// This hook is used to initialize crash reporting settings.
//
// This hook is called by WinMain.
//
void OXTModeSetupCrashReporting(void);

// These hooks are used to create mode-specific syntax objects.
//
// They are called by the OXTN_new_* methods.
//
OXTStatement *OXTModeNewCommand(int2 which);
OXTExpression *OXTModeNewFunction(int2 which);

// This hook is used to determine whether to queue stacks that are wanting to
// be opened (e.g. via an AppleEvent OpenDoc event).
//
// It is called by DoOpenDoc (osxspec.cpp).
//
bool OXTModeShouldQueueOpeningStacks(void);

// This hook is used to determine what the 'parent' window should be when a
// dialog is opened.
//
Window OXTModeGetParentWindow(void);

// This hook is called whenever the engine wants to process more events.
void OXTModeQueueEvents(void);

// This hook is used to activate (passive) IME.
void OXTModeActivateIme(OXTStack *stack, bool activate);
// This hook is used to configure an IME session.
void OXTModeConfigureIme(OXTStack *stack, bool enabled, int32_t x, int32_t y);

// This hook is used to determine whether there is a notion of 'home' stack.
// The 'home' stack is one which sits at the root of all others and all
// messages pass through it from other stacks. Server and IDE engines have
// home stacks, standalones and installers do not.
bool OXTModeHasHomeStack(void);

// Property getters & setters

#ifdef MODE_DEVELOPMENT
void OXTModeGetRevCrashReportSettings(OXTExecContext& ctxt, OXTArrayRef& r_settings);
void OXTModeSetRevCrashReportSettings(OXTExecContext& ctxt, OXTArrayRef p_settings);
void OXTModeGetRevObjectListeners(OXTExecContext& ctxt, uindex_t& r_count, OXTStringRef*& r_listeners);
void OXTModeGetRevPropertyListenerThrottleTime(OXTExecContext& ctxt, uinteger_t& r_time);
void OXTModeSetRevPropertyListenerThrottleTime(OXTExecContext& ctxt, uinteger_t p_time);
#endif

// IM-2014-08-08: [[ Bug 12372 ]] Check if pixel scaling should be enabled.
bool OXTModeGetPixelScalingEnabled(void);

// Check if this mode is allowed to change the pixel scaling settings.
bool OXTModeCanEnablePixelScaling(void);

// Hook called in X_close for any mode-specific finalization.
void OXTModeFinalize(void);

#endif
