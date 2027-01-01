/* Copyright (C) 2024-2026 OpenXTalk Contributors.

This file is part of LiveCode / OpenXTalk.

LiveCode is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation. */

/* Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
   (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
   Seth Morrow (2026) and Tom Perry (2026); its Git history and CHANGELOG.md
   say what changed. */

////////////////////////////////////////////////////////////////////////////////
//
//  Private Source File:
//    respring.cpp
//
//  Description:
//    Implementation of _internal respring command.
//    Closes all stacks, clears per-session state, and reloads the
//    home stack from scratch — an in-process restart without quitting.
//
//    Usage from script:
//      _internal respring
//
//    The command works in two phases:
//      1. exec_ctxt sets a flag and, on macOS, quits, to safely unwind the
//         handler chain (same mechanism as the quit command).
//      2. OXTRespringDoRespring() is called from the main loop after
//         the handler chain has fully unwound. It performs the actual
//         teardown and reload.
//
//    This is a cross-platform function that works on macOS, Windows,
//    and Linux. It only touches the stack layer — all engine
//    infrastructure (screen, fonts, graphics, templates, extensions,
//    printer, theme) is left intact.
//
////////////////////////////////////////////////////////////////////////////////

#include "prefix.h"

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "oxtio.h"

#include "exec.h"
#include "handler.h"
#include "scriptpt.h"
#include "newobj.h"
#include "cmds.h"
#include "oxterror.h"
#include "scriptflow.h"
#include "globals.h"
#include "scriptresult.h"
#include "currentstacks.h"
#include "lockmessages.h"
#include "mainloop.h"
#include "startup.h"
#include "inputstate.h"
#include "messagepath.h"
#include "closedstacks.h"
#include "engine-settings.h"
#include "express.h"
#include "internal.h"
#include "debug.h"

#include "dispatch.h"
#include "stack.h"
#include "stacklst.h"
#include "cardlst.h"
#include "sellst.h"
#include "undolst.h"
#include "image.h"
#include "osspec.h"

#include "respring.h"

#ifndef _MACOSX
#include "license.h"

extern uint4 OXTstartupstack_length;
extern uint1 OXTstartupstack[];
extern bool OXTFiltersDecompress(OXTDataRef p_source, OXTDataRef& r_result);
extern void send_startup_message(bool p_do_relaunch = true);
#endif

////////////////////////////////////////////////////////////////////////////////

// Global flag: set by exec_ctxt, checked by the main loop.
static Boolean s_respring_pending = False;

Boolean OXTRespringIsPending(void)
{
    return s_respring_pending;
}

// The standalone and installer engines do not link this file: the main loop is told of it here
// (mainloop.h). The web IDE's engine has a main loop of its own (em-dc-mainloop.cpp) that never
// asks: _internal respring does nothing on the web.
static struct OXTRespringRegistrar {
    OXTRespringRegistrar() {
        OXTMainLoopSetRespring(OXTRespringIsPending, OXTRespringDoRespring);
    }
} s_respring_registrar;

////////////////////////////////////////////////////////////////////////////////

OXTInternalRespring::OXTInternalRespring(void)
{
}

OXTInternalRespring::~OXTInternalRespring(void)
{
}

Parse_stat OXTInternalRespring::parse(OXTScriptPoint& sp)
{
    return PS_NORMAL;
}

void OXTInternalRespring::exec_ctxt(OXTExecContext &ctxt)
{
    // Set the respring flag. The actual work happens in
    // OXTRespringDoRespring() after the handler chain has unwound:
    // the main loop checks the flag before each iteration.
    s_respring_pending = True;

#ifdef _MACOSX
    // Trigger the same quit/exitall mechanism the engine uses for
    // the "quit" command. This causes OXTHandler::exec to break out
    // of its statement loop and unwind cleanly back to X_main_loop.
    // (Not elsewhere: this way out crashes on Windows.)
    OXTEngineQuitAndExitHandlers();
#endif
}

////////////////////////////////////////////////////////////////////////////////

// Load the home stack again, as at the start of the engine
#ifdef _MACOSX
static Boolean OXTRespringReload(void)
{
    // Re-run the dispatcher's startup sequence.
    // In development mode this decompresses and loads the embedded
    // startup stack (the IDE environment stack).
    return OXTdispatcher->startup() == IO_NORMAL;
}
#else
static Boolean OXTRespringReload(void)
{
    // Re-load the environment following the same sequence as
    // OXTDispatch::startup() in mode_development_startup.cpp, but without
    // entering a nested X_main_loop().
    //
    // Normal boot order:
    //   1. Decompress & read the embedded startup (environment) stack
    //   2. Send "startup" to it — its script sets "the result" to
    //      the home stack path
    //   3. Destroy the startup stack
    //   4. Load the home stack by name from "the result"
    //   5. send_startup_message(false) on the home stack
    //   6. Open the home stack

    OXTdispatcher->setstartfolders();

    OXTStack *sptr = nil;

    // Step 1: Decompress and read the embedded startup stack
    {
        OXTAutoDataRef t_decompressed;
        {
            OXTAutoDataRef t_compressed;
            if (!OXTDataCreateWithBytes((const char_t*)OXTstartupstack,
                                       OXTstartupstack_length,
                                       &t_compressed) ||
                !OXTFiltersDecompress(*t_compressed, &t_decompressed))
                return False;
        }

        IO_handle stream = OXTS_fakeopen(OXTDataGetBytePtr(*t_decompressed),
                                        OXTDataGetLength(*t_decompressed));

        IO_stat stat = OXTdispatcher->readfile(NULL, NULL, stream, sptr);
        OXTS_close(stream);

        /* FRAGILE */ memset((void *)OXTDataGetBytePtr(*t_decompressed), 0,
                             OXTDataGetLength(*t_decompressed));

        if (stat != IO_NORMAL || sptr == nil)
            return False;
    }

    OXTscreen -> bringprogramtofront();

    // Step 2: Send startup message to the environment stack
    OXTLicenseSetEnvironmentActive(true);
    sptr -> setfilename(OXTStartupGetEnginePath());
    OXTDefaultStackSetForGood(OXTdispatcher->getstacks());

    OXTDefaultStackGet() -> setextendedstate(true, ECS_DURING_STARTUP);
    OXTDefaultStackGet() -> message(OXTM_start_up, nil, False, True);
    OXTDefaultStackGet() -> setextendedstate(false, ECS_DURING_STARTUP);

    if (OXTEngineIsQuitting())
    {
        OXTEngineCancelQuit();
        return False;
    }

    // Step 3: Check the result — the startup stack's script should have
    // set it to the home stack path
    {
        OXTExecContext ctxt(nil, nil, nil);
        OXTValueRef t_valueref = nil;
        OXTScriptResultCopy(t_valueref);

        if (!OXTValueIsEmpty(t_valueref))
        {
            // Step 3a: Destroy the startup/environment stack
            OXTdispatcher->destroystack(sptr, True);
            OXTTopStackSet(nil);
            OXTEngineCancelQuit();
            OXTLicenseSetEnvironmentActive(false);

            // Step 4: Load the home stack by name

            OXTNewAutoNameRef t_name;
            if (ctxt.ConvertToName(t_valueref, &t_name))
            {
                sptr = OXTdispatcher->findstackname(*t_name);
                if (sptr == NULL)
                    OXTdispatcher->loadfile(OXTNameGetString(*t_name), sptr);
            }

            OXTValueRelease(t_valueref);

            if (sptr == nil)
                return False;
        }
        else
        {
            // No result — just open the startup stack directly
            OXTValueRelease(t_valueref);
        }
    }

    // Step 5 & 6: Set up and open the home stack
    if (!OXTEngineIsQuitting())
    {
        OXTEngineChangeAllowInterrupts(true);
        sptr -> setparent(OXTdispatcher);
        OXTDefaultStackSetForGood(OXTdispatcher->getstacks());

        send_startup_message(false);

        if (!OXTEngineIsQuitting())
            sptr -> open();
    }

    return True;
}
#endif

////////////////////////////////////////////////////////////////////////////////
//
//  OXTRespringDoRespring — called from the main loop after the handler
//  chain has fully unwound (the quit caused X_main_loop to exit).
//
//  Phase 1: Teardown — close all stacks and clear per-session state.
//  Phase 2: Reload — re-run startup() to load the home stack afresh.
//
//  Returns true on success, false on failure.
//
////////////////////////////////////////////////////////////////////////////////

Boolean OXTRespringDoRespring(void)
{
    // Clear the pending flag
    s_respring_pending = False;

    //
    // Phase 1: Teardown
    //

    // Lock messages so no scripts fire during teardown
    OXTMessagesSetLocked(true);

    // Close all open stack windows
    OXTOpenStacksCloseAll();

#ifndef _MACOSX
    // Closing the home stack quits — the engine goes on
    OXTEngineCancelQuit();
    OXTExitToTop::SetAsked(false);
#endif

    // The closed stacks that wait to be destroyed
    OXTClosedStacksDestroy();

#ifndef _MACOSX
    // Once more, in case destroy triggered it
    OXTEngineCancelQuit();
#endif

    // Clear selection and undo state
    OXTSelectedObjectsClear(false);
    OXTUndoForget();

    // Clear card history lists
    OXTRecentCardsForgetAll();

    // Clear front/backscript lists (these are object reference chains)
    OXTMessagePathForgetScripts();

    // No stack is the default stack, in front or has the mouse or the keyboard
    OXTCurrentStacksForgetAll();
    OXTInputSetMouseStack(nil);
    OXTInputSetClickStack(nil);

    // Clear the message stack reference of the clip that plays
    if (OXTAudioClip::getplaying() != nil)
        OXTAudioClip::setmessagestack(nil);

    // Destroy all loaded stacks from the dispatcher's internal list.
    // This deletes all mainstack and substack objects but keeps the
    // dispatcher itself alive.
    OXTdispatcher->clearstacks();

    // Reset image cache
    OXTCachedImageRep::init();

    //
    // Phase 2: Reload
    //

    // Reset quit/exit flags so the engine doesn't shut down
    OXTEngineCancelQuit();
    OXTExitToTop::SetAsked(false);
    OXTDebugger::SetTraceAbort(false);
    OXTDebugger::SetTraceReturn(false);

    // Unlock messages before startup (scripts need to run)
    OXTMessagesSetLocked(false);

    // Clear the result
    OXTScriptResultClear();

    return OXTRespringReload();
}
