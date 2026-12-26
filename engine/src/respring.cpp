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
//      2. MCRespringDoRespring() is called from the main loop after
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
#include "mcio.h"

#include "exec.h"
#include "handler.h"
#include "scriptpt.h"
#include "newobj.h"
#include "cmds.h"
#include "mcerror.h"
#include "exec-keywords.h"
#include "globals.h"
#include "scriptresult.h"
#include "startup.h"
#include "inputstate.h"
#include "messagepath.h"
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

#if defined(_MACOSX) /* OXT-TOM: macOS */
#include "respring.h"
#else /* OXT-TOM: Windows */
#include "respring.h"
#include "license.h"
#if defined(_WINDOWS)
#include "w32dc.h"
#endif

extern uint4 MCstartupstack_length;
extern uint1 MCstartupstack[];
extern bool MCFiltersDecompress(MCDataRef p_source, MCDataRef& r_result);
#endif /* OXT-TOM */

////////////////////////////////////////////////////////////////////////////////

// Global flag: set by exec_ctxt, checked by the main loop.
static Boolean s_respring_pending = False;

Boolean MCRespringIsPending(void)
{
    return s_respring_pending;
}

// OXT-Beyond: every platform's main loop calls the respring through these
// pointers (desktop.cpp on macOS), so that the standalone and installer
// engines, which do not link this file, need no respring code
// Function pointers in dskmain.cpp — register ourselves at startup
#if defined(__EMSCRIPTEN__)
// OXT-Beyond: the web IDE's engine has no dskmain.cpp, and its main loop
// (em-dc-mainloop.cpp) never respins, so the pointers are defined here
// and nothing calls them: _internal respring does nothing on the web
Boolean (*MCRespringIsPendingPtr)(void) = nil;
Boolean (*MCRespringDoRespringPtr)(void) = nil;
#else
extern Boolean (*MCRespringIsPendingPtr)(void);
extern Boolean (*MCRespringDoRespringPtr)(void);
#endif

// Auto-register via static initializer
static struct MCRespringRegistrar {
    MCRespringRegistrar() {
        MCRespringIsPendingPtr = MCRespringIsPending;
        MCRespringDoRespringPtr = MCRespringDoRespring;
    }
} s_respring_registrar;

////////////////////////////////////////////////////////////////////////////////

extern void send_startup_message(bool p_do_relaunch = true);

////////////////////////////////////////////////////////////////////////////////

MCInternalRespring::MCInternalRespring(void)
{
}

MCInternalRespring::~MCInternalRespring(void)
{
}

Parse_stat MCInternalRespring::parse(MCScriptPoint& sp)
{
    return PS_NORMAL;
}

void MCInternalRespring::exec_ctxt(MCExecContext &ctxt)
#if defined(_MACOSX) /* OXT-TOM: macOS */
{
    // Set the respring flag. The actual work happens in
    // MCRespringDoRespring() after the handler chain has unwound.
#else /* OXT-TOM: Windows */
{
    // Just set the flag. The main loop checks it before each iteration.
    // Do NOT quit here — the unwind path crashes on Windows.
#endif /* OXT-TOM */
#if defined(_MACOSX) /* OXT-TOM: macOS */
    s_respring_pending = True;

    // Trigger the same quit/exitall mechanism the engine uses for
    // the "quit" command. This causes MCHandler::exec to break out
    // of its statement loop and unwind cleanly back to X_main_loop.
    MCEngineQuitAndExitHandlers();
#else /* OXT-TOM: Windows */
    s_respring_pending = True;
#endif /* OXT-TOM */
}

////////////////////////////////////////////////////////////////////////////////
//
//  MCRespringDoRespring — called from the main loop after the handler
//  chain has fully unwound (the quit caused X_main_loop to exit).
//
//  Phase 1: Teardown — close all stacks and clear per-session state.
//  Phase 2: Reload — re-run startup() to load the home stack afresh.
//
//  Returns true on success, false on failure.
//
////////////////////////////////////////////////////////////////////////////////

Boolean MCRespringDoRespring(void)
{
    // Clear the pending flag
    s_respring_pending = False;

    //
    // Phase 1: Teardown
    //

    // Lock messages so no scripts fire during teardown
    MClockmessages = True;

    // Close all open stack windows (MCstacks is the open-window list)
    if (MCstacks != nil)
        MCstacks->closeall();
#if defined(_MACOSX) /* OXT-TOM: macOS */

#else /* OXT-TOM: Windows */

    // Closing the home stack quits — the engine goes on
    MCEngineCancelQuit();
    MCexitall = False;

#endif /* OXT-TOM */
    // Drain the pending-destroy list
    if (MCtodestroy != nil && !MCtodestroy->isempty())
#if defined(_MACOSX) /* OXT-TOM: macOS */
        MCtodestroy->destroy();
#else /* OXT-TOM: Windows */
        MCtodestroy->destroy();

    // Once more, in case destroy triggered it
    MCEngineCancelQuit();
#endif /* OXT-TOM */

    // Clear selection and undo state
    if (MCselected != nil)
        MCselected->clear(False);
    if (MCundos != nil)
        MCundos->freestate();

    // Clear card history lists
    MCRecentCardsForgetAll();

    // Clear front/backscript lists (these are object reference chains)
    MCMessagePathForgetScripts();

    // Null out all global stack handle pointers
    MCtopstackptr = nil;
    MCdefaultstackptr = nil;
    MCstaticdefaultstackptr = nil;
    MCInputSetMouseStack(nil);
    MCInputSetClickStack(nil);
    MCfocusedstackptr = nil;

    // Clear the message stack reference of the clip that plays
    if (MCAudioClip::getplaying() != nil)
        MCAudioClip::setmessagestack(nil);

    // Destroy all loaded stacks from the dispatcher's internal list.
    // This deletes all mainstack and substack objects but keeps the
    // dispatcher itself alive.
    MCdispatcher->clearstacks();
#if defined(_MACOSX) /* OXT-TOM: macOS */

    // Reset image cache
    MCCachedImageRep::init();

#else /* OXT-TOM: Windows */

#endif /* OXT-TOM */
    //
    // Phase 2: Reload
    //

    // Reset quit/exit flags so the engine doesn't shut down
    MCEngineCancelQuit();
    MCexitall = False;
    MCDebugger::SetTraceAbort(false);
    MCDebugger::SetTraceReturn(false);

    // Unlock messages before startup (scripts need to run)
    MClockmessages = False;

    // Clear the result
    MCScriptResultClear();
#if defined(_MACOSX) /* OXT-TOM: macOS */

    // Re-run the dispatcher's startup sequence.
    // In development mode this decompresses and loads the embedded
    // startup stack (the IDE environment stack).
    IO_stat t_stat;
    t_stat = MCdispatcher->startup();
    if (t_stat != IO_NORMAL)
#else /* OXT-TOM: Windows */

    // Re-load the environment following the same sequence as
    // MCDispatch::startup() in mode_development.cpp, but without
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

    // Re-init image cache
    MCCachedImageRep::init();

    MCStack *sptr = nil;

    // Step 1: Decompress and read the embedded startup stack
    {
        MCAutoDataRef t_decompressed;
        {
            MCAutoDataRef t_compressed;
            /* UNCHECKED */ MCDataCreateWithBytes((const char_t*)MCstartupstack,
                                                  MCstartupstack_length,
                                                  &t_compressed);
            /* UNCHECKED */ MCFiltersDecompress(*t_compressed, &t_decompressed);
        }

        IO_handle stream = MCS_fakeopen(MCDataGetBytePtr(*t_decompressed),
                                        MCDataGetLength(*t_decompressed));

        IO_stat stat = MCdispatcher->readfile(NULL, NULL, stream, sptr);
        MCS_close(stream);

        /* FRAGILE */ memset((void *)MCDataGetBytePtr(*t_decompressed), 0,
                             MCDataGetLength(*t_decompressed));

        if (stat != IO_NORMAL || sptr == nil)
            return False;
    }

#if defined(_WINDOWS)
    SetForegroundWindow(((MCScreenDC *)MCscreen) -> getinvisiblewindow());
#endif

    // Step 2: Send startup message to the environment stack
    MCenvironmentactive = True;
    sptr -> setfilename(MCStartupGetEnginePath());
    MCdefaultstackptr = MCstaticdefaultstackptr = MCdispatcher->getstacks();

    MCdefaultstackptr -> setextendedstate(true, ECS_DURING_STARTUP);
    MCdefaultstackptr -> message(MCM_start_up, nil, False, True);
    MCdefaultstackptr -> setextendedstate(false, ECS_DURING_STARTUP);

    if (MCEngineIsQuitting())
    {
        MCEngineCancelQuit();
#endif /* OXT-TOM */
#if defined(_MACOSX) /* OXT-TOM: macOS */
        return False;
#else /* OXT-TOM: Windows */
        return False;
    }

    // Step 3: Check the result — the startup stack's script should have
    // set it to the home stack path
    {
        MCExecContext ctxt(nil, nil, nil);
        MCValueRef t_valueref = nil;
        MCScriptResultCopy(t_valueref);

        if (!MCValueIsEmpty(t_valueref))
        {
            // Step 3a: Destroy the startup/environment stack
            MCdispatcher->destroystack(sptr, True);
            MCtopstackptr = nil;
            MCEngineCancelQuit();
            MCenvironmentactive = False;

            // Step 4: Load the home stack by name

            MCNewAutoNameRef t_name;
            if (ctxt.ConvertToName(t_valueref, &t_name))
            {
                sptr = MCdispatcher->findstackname(*t_name);
                if (sptr == NULL)
                    MCdispatcher->loadfile(MCNameGetString(*t_name), sptr);
            }

            MCValueRelease(t_valueref);

            if (sptr == nil)
                return False;
        }
        else
        {
            // No result — just open the startup stack directly
            MCValueRelease(t_valueref);
        }
    }

    // Step 5 & 6: Set up and open the home stack
    if (!MCEngineIsQuitting())
    {
        MCEngineChangeAllowInterrupts(true);
        sptr -> setparent(MCdispatcher);
        MCdefaultstackptr = MCstaticdefaultstackptr = MCdispatcher->getstacks();

        send_startup_message(false);

        if (!MCEngineIsQuitting())
            sptr -> open();
    }
#endif /* OXT-TOM */

    return True;
}
