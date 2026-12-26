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

//
// globals for MetaCard
//
#ifndef __MC_GLOBALS__
#define __MC_GLOBALS__

#include "foundation.h"
#include "foundation-auto.h"
#include "mcstring.h"
#include "imagelist.h"
#include "parsedef.h"
#include "sysdefs.h"
#include "mcsemaphore.h"

#include "object.h"
#include "card.h"
#include "group.h"
#include "aclip.h"
#include "stack.h"
#include "player.h"
#include "image.h"
#include "magnify.h"
#include "field.h"
#include "tooltip.h"
#include "actions.h"

#include "foundation-locale.h"

typedef struct _Streamnode Streamnode;

////////////////////////////////////////////////////////////////////////////////
//
//  GLOBAL VARIABLES
//


extern uint2 MCsiguser1;
extern uint2 MCsiguser2;
extern int4 MCshellfd;

extern Boolean MCswapbytes;

extern MCUndolist *MCundos;
extern MCSellist *MCselected;
extern MCStacklist *MCstacks;
extern MCStacklist *MCtodestroy;
extern MCDispatch *MCdispatcher;
extern MCStackHandle MCtopstackptr;
extern MCStackHandle MCdefaultstackptr;
extern MCStackHandle MCstaticdefaultstackptr;
extern MCStackHandle MCfocusedstackptr;
extern MCObjectPartHandle MCtargetptr;
extern MCCardHandle MCdynamiccard;
extern Boolean MCdynamicpath;
extern MCObjectHandle MCerrorptr;
extern MCObjectHandle MCerrorlockptr;

extern MCTooltipHandle MCtooltip;

extern MCUIDC *MCscreen;

extern Boolean MCalarm;

extern MCError *MCperror;
extern MCError *MCeerror;
extern MCVariable *MCmb;
extern MCVariable *MCeach;
extern MCVariable *MCresult;
extern MCExecResultMode MCresultmode;
extern MCVariable *MCglobals;
extern Boolean MCexitall;

// global properties

extern MCSemaphore MCtrylock;
extern MCSemaphore MCerrorlock;
extern Boolean MClockerrors;
extern Boolean MClockmessages;


// Locales
extern MCLocaleRef kMCBasicLocale;
extern MCLocaleRef kMCSystemLocale;

// A callback to invoke to fetch the current mainwindow to use for modal dialog
// parenting.
typedef void *(*MCMainWindowCallback)(void);

////////////////////////////////////////////////////////////////////////////////
//
//  LIFECYCLE
//

struct X_init_options
{
    /* Standard argc, argv and envp */
    int argc = 0;
    MCStringRef *argv = nullptr;
    MCStringRef *envp = nullptr;
    
    /* Specifies the base folder to use to resolve relative library paths */
    MCStringRef app_code_path = nullptr;

    /* Specifies the root main window of the application */
    MCMainWindowCallback main_window_callback = nullptr;
};

/* What whoever starts a desktop engine, or its command line, asks of the screen.
 * They stay as they are from X_init on. */
struct X_screen_options
{
    /* -display (Linux): the X display to open, or nil for the one of the
     * DISPLAY variable */
    char *display_name = nullptr;

    /* -visualid (Linux): the X visual to draw with, or 0 for the best one */
    uint32_t visual_id = 0;

    /* The main_window_callback of the X_init_options (Windows): it gives the
     * window that the first of the engine's windows is to belong to */
    MCMainWindowCallback main_window_callback = nullptr;
};
const X_screen_options& X_get_screen_options(void);

/* These are the main lifecycle functions. They are implemented separately for
 * desktop, server, mobile and emscripten engines. */
bool X_init(const X_init_options& p_options);
bool X_main_loop_iteration(void);
int X_close(void);

/* Why X_init has failed (desktop only), for main to tell the user in the
 * platform's own way. r_is_told: X_init has said so on the terminal already.
 * There is no reason if it was only asked for its options (-h). */
void X_get_startup_error(MCStringRef& r_reason, bool& r_is_told);

// OXT-Beyond: true from the moment X_close starts to take the engine apart.
// A signal's handler that would send a message to the default stack must
// not once it is (handle_signal's SIGTERM, dsklnx.cpp).
bool X_is_closing(void);

bool X_open(int argc, MCStringRef argv[], MCStringRef envp[]);
void X_clear_globals(void);
void X_initialize_names(void);

////////////////////////////////////////////////////////////////////////////////
//
//  HOOK REGISTRATION
//

struct MCHookGlobalHandlersDescriptor
{
    bool (*can_handle)(MCNameRef message_name);
    bool (*handle)(MCNameRef message, MCParameter *parameters, Exec_stat& r_result);
};

struct MCHookNativeControlsDescriptor
{
    bool (*lookup_type)(MCStringRef name, intenum_t& r_type);
    bool (*lookup_property)(MCStringRef name, intenum_t& r_type);
    bool (*lookup_action)(MCStringRef name, intenum_t& r_type);
    bool (*create)(intenum_t type, void*& r_control);
    bool (*action)(intenum_t action, void *control, MCValueRef *arguments, uindex_t argument_count);
};

enum MCHookType
{
    kMCHookGlobalHandlers,
    kMCHookNativeControls,
};

struct MCHook;

typedef bool (*MCHookForEachCallback)(void *context, void *descriptor);

bool MCHookRegister(MCHookType type, void *descriptor);
void MCHookUnregister(MCHookType type, void *descriptor);
bool MCHookForEach(MCHookType type, MCHookForEachCallback callback, void *context);

////////////////////////////////////////////////////////////////////////////////
//
//  GLOBAL HANDLERS
//

bool MCIsGlobalHandler(MCNameRef name);
bool MCRunGlobalHandler(MCNameRef message, MCParameter *parameters, Exec_stat& r_result);

////////////////////////////////////////////////////////////////////////////////
//
//  NATIVE CONTROLS
//

bool MCLookupNativeControlType(MCStringRef p_type_name, intenum_t& r_type);
bool MCLookupNativeControlProperty(MCStringRef p_name, intenum_t& r_prop);
bool MCLookupNativeControlAction(MCStringRef p_name, intenum_t& r_action);
bool MCCreateNativeControl(intenum_t type, void*& r_control);
bool MCPerformNativeControlAction(intenum_t action, void *control, MCValueRef *arguments, uindex_t argument_count);

///////////////////////////////////////////////////////////////////////////////

#endif
