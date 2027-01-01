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

#include "em-dc.h"
#include "em-javascript.h"
#include "em-view.h"
#include "em-async.h"
#include "em-event.h"
#include "em-util.h"
#include "em-liburl.h"

#include "osspec.h"
#include "eventqueue.h"
#include "redraw.h"
#include "dispatch.h"
#include "dragdrop.h"
#include "globals.h"
#include "currentstacks.h"
#include "engine-settings.h"
#include "startup.h"
#include "interface-settings.h"
#include "inputstate.h"
#include "cursors.h"
#include "graphics_util.h"
#include "image.h"
#include "imagebitmap.h"
#include "clipboard.h"
#include "em-clipboard.h"
#include "em-printer.h"
#include "em-font.h"
#include "stacklst.h"
#include "mode.h"

#include <emscripten.h>
#include <vector>

/* ================================================================
 * Globals
 * ================================================================ */


/* ================================================================
 * Helper Functions
 * ================================================================ */

OXTRectangle OXTEmscriptenGetDisplayRect()
{
	uint32_t t_left, t_top, t_right, t_bottom;
	OXTEmscriptenGetDisplayRect(&t_left, &t_top, &t_right, &t_bottom);
	
	return OXTRectangleMake(t_left, t_top, t_right - t_left, t_bottom - t_top);
}

static void OXTEmscriptenFitFullscreenStacks();

/* The browser's window changed size, or its pixels did (a zoom, or the
 * window moved to another screen): the screen is the part of the page
 * that the window shows, so the stacks hear desktopChanged, as the
 * desktop's do when the screens change */
extern "C" OXT_DLLEXPORT_DEF bool
OXTEmscriptenHandleScreenChanged()
{
	if (OXTscreen == nil || OXTDefaultStackGet() == nil)
		return false;

	OXTEmscriptenFitFullscreenStacks();

	OXTscreen->delaymessage(OXTDefaultStackGet()->getcurcard(), OXTM_desktop_changed);
	return true;
}

/* OXT-Beyond: a fullscreen stack's window covers the screen, and on the
 * web the screen is the page's viewport, which changes with the browser's
 * window. The engine sized the window to the screen only when something
 * else made it look again: the page's canvas moving reshaped it
 * (OXTStack::view_configure()), and a centred canvas moves when the page
 * gets WIDER, but a canvas as wide as the page cannot move left as the
 * page narrows, so a fullscreen stack grew with the page and never shrank
 * back (issue 515, "exactFit" and every other fullscreenMode). Each open
 * fullscreen stack now takes the new screen, as a desktop's fullscreen
 * window takes a new display. Stacks that are not fullscreen are left as
 * they were: the page resizing never resizes those. The stacks are
 * collected first, because a resize sends messages whose handlers can
 * open or close stacks. */
static void OXTEmscriptenFitFullscreenStacks()
{
	if (!OXTStartupHasUI())
		return;

	for (const OXTStackHandle &t_handle : OXTOpenStacksGetAll())
	{
		if (t_handle.IsValid() && OXTOpenStacksHas(t_handle) &&
		    t_handle->view_getfullscreen() &&
		    t_handle->getwindowalways() != nil)
			t_handle->view_update_transform();
	}
}

/* OXT-Beyond: the window of <p_stack> moved on the screen while it was
 * on it (em-dc.js): the page moved its canvas, as a centred page does
 * when the browser's window is resized, or the user dragged it. A menu
 * that is open is a window of its own, fixed where it opened, so it
 * would be left behind: it closes, as the desktop engines close it when
 * the system cancels it (OXTPlatformHandleWindowCancel()), and as a
 * browser closes a <select>'s list. A menu's own window moving (a
 * cascade opening beside it) or a tooltip's leaves it open. */
extern "C" OXT_DLLEXPORT_DEF bool
OXTEmscriptenHandleWindowMoved(OXTStack *p_stack)
{
	if (!OXTStartupHasUI() || p_stack == nil || OXTdispatcher->getmenu() == nil)
		return false;

	switch (p_stack->getmode())
	{
		case WM_TOP_LEVEL:
		case WM_TOP_LEVEL_LOCKED:
		case WM_MODELESS:
		case WM_PALETTE:
		case WM_MODAL:
		case WM_SHEET:
		case WM_DRAWER:
			break;
		default:
			return false;
	}

	OXTdispatcher->closemenus();
	return true;
}

/* OXT-Beyond: the mouse went down on the page outside every stack's
 * window, or the page lost the focus (em-event.js): a click on the page
 * around the windows, on a window's frame or on a native layer, or in
 * another window. On the desktop a menu that is open takes every click
 * until it closes, and a click outside it cancels it
 * (OXTPlatformHandleWindowCancel()); on the web such a click reached no
 * stack, so the menu stayed open until its button was clicked again. It
 * closes, with no menuPick, as a click outside it on a stack closes it. */
extern "C" OXT_DLLEXPORT_DEF bool
OXTEmscriptenHandleMenuCancel()
{
	if (!OXTStartupHasUI() || OXTdispatcher->getmenu() == nil)
		return false;

	OXTdispatcher->closemenus();
	return true;
}

/* ================================================================
 * Initialization / Finalization
 * ================================================================ */

extern "C" bool OXTEmscriptenDCInitializeJS();
bool OXTEmscriptenDCInitialize()
{
	return OXTEmscriptenDCInitializeJS();
}

extern "C" void OXTEmscriptenDCFinalizeJS();
void OXTEmscriptenDCFinalize()
{
	OXTEmscriptenDCFinalizeJS();
}

/* ================================================================
 * Construction/Destruction
 * ================================================================ */

OXTUIDC *
OXTCreateScreenDC()
{
	return new OXTScreenDC;
}

OXT_DLLEXPORT_DEF OXTStack *
OXTEmscriptenGetStackForWindow(Window p_window)
{
	if (!OXTStartupHasUI()) return nil;
	
	OXTStack *t_stack = OXTdispatcher->findstackd(p_window);

	return t_stack;
}

OXT_DLLEXPORT_DEF bool
OXTEmscriptenStackIsEnabled(OXTStack *p_stack)
{
	if (!OXTStartupHasUI() || p_stack == nil)
		return false;

	return OXTEmscriptenStackTakesEvents(p_stack);
}

/* OXT-Beyond: whether a stack is open as a menu (a pulldown, popup, option
 * or combo box list, or a cascade). On the desktop a menu takes the mouse
 * while it is open but never the keyboard, and stays where it is in the
 * stack of windows: em-event.js neither gives it the keyboard nor brings
 * it to the front when it is pressed. Given the keyboard, the menu that
 * was pressed lost it again as the press went on (its button's mdown()
 * unfocuses its menu), and that closed the cascade of the item under the
 * pointer: an item with a submenu could not be tapped open. */
OXT_DLLEXPORT_DEF bool
OXTEmscriptenStackIsMenu(OXTStack *p_stack)
{
	if (!OXTStartupHasUI() || p_stack == nil)
		return false;

	switch (p_stack->getmode())
	{
	case WM_PULLDOWN:
	case WM_POPUP:
	case WM_OPTION:
	case WM_CASCADE:
	case WM_COMBO:
		return true;
	default:
		return false;
	}
}

OXT_DLLEXPORT_DEF
bool OXTEmscriptenHandleMousePress(OXTStack *p_stack, uint32_t p_time, uint32_t p_modifiers, OXTMousePressState p_state, int32_t p_button)
{
	if (!OXTStartupHasUI()) return false;

	/* OXT-Beyond: not on a stack under a modal dialog */
	if (!OXTEmscriptenStackTakesEvents(p_stack))
		return true;

	OXTScreenDC *t_dc = static_cast<OXTScreenDC *>(OXTscreen);
	t_dc->update_mouse_press_state(p_state, p_button);

	/* OXT-Beyond: the button going up drops what a drag carries */
	if (t_dc->drag_mouse_press(p_state))
		return true;

	OXTEventQueuePostMousePress(p_stack, p_time, p_modifiers, p_state, p_button);

	return true;
}

OXT_DLLEXPORT_DEF
bool OXTEmscriptenHandleMouseWheel(OXTStack *p_stack, uint32_t p_time, uint32_t p_modifiers, int32_t p_dh, int32_t p_dv)
{
	if (!OXTStartupHasUI()) return false;

	/* OXT-Beyond: not on a stack under a modal dialog */
	if (!OXTEmscriptenStackTakesEvents(p_stack))
		return true;

	return OXTEventQueuePostMouseWheel(p_stack, p_time, p_modifiers, p_dh, p_dv);
}

static inline OXTPoint OXTEmscriptenWindowToGlobalLoc(OXTStack *p_stack, const OXTPoint &p_loc)
{
	OXTRectangle t_window_rect = p_stack->view_getrect();
	return OXTPointOffset(p_loc, t_window_rect.x, t_window_rect.y);
}

OXT_DLLEXPORT_DEF
bool OXTEmscriptenHandleMousePosition(OXTStack *p_stack, uint32_t p_time, uint32_t p_modifiers, int32_t p_x, int32_t p_y)
{
	if (!OXTStartupHasUI()) return false;

	/* OXT-Beyond: not over a stack under a modal dialog */
	if (!OXTEmscriptenStackTakesEvents(p_stack))
		return true;

	OXTScreenDC *t_dc = static_cast<OXTScreenDC *>(OXTscreen);
	
	OXTPoint t_position = OXTPointMake(p_x, p_y);
	if (p_stack)
		t_position = OXTEmscriptenWindowToGlobalLoc(p_stack, t_position);
	if (t_dc->update_mouse_position(t_position, p_stack))
		OXTEventQueuePostMousePosition(p_stack, p_time, p_modifiers, p_x, p_y);

	return true;
}

/* The beep's defaults, as the Windows engine's */
#define kOXTEmscriptenBeepPitch 440
#define kOXTEmscriptenBeepDuration 100
#define kOXTEmscriptenBeepLoudness 100

OXTScreenDC::OXTScreenDC()
	: m_main_window(nil), m_mouse_button_state(0),
	  m_drag_state(kOXTEmscriptenDragStateNone),
	  m_drag_click(false),
	  m_beep_pitch(kOXTEmscriptenBeepPitch),
	  m_beep_duration(kOXTEmscriptenBeepDuration),
	  m_beep_loudness(kOXTEmscriptenBeepLoudness)
{
	m_mouse_position = OXTPointMake(-1,-1);
	m_mouse_stack = nil;
}

OXTScreenDC::~OXTScreenDC()
{
}

Boolean
OXTScreenDC::open()
{
	/* OXT-Beyond: the colours of Windows 10's light theme, as the Windows
	 * engine sets them when it starts (OXTWin32UpdateSystemColors, and the
	 * hilite colour that it reads from the registry) and as the web theme
	 * gives them to controls (em-theme.cpp): the background of a stack
	 * with none of its own, and the hiliteColor and accent colour, which
	 * data grids and selected text show. They were the engine's own
	 * defaults: mid grey (#C0C0C0) and navy. */
	background_pixel.red = background_pixel.green = background_pixel.blue = 0xF0F0;
	OXTSystemColorSettings t_colors;
	t_colors = OXTInterfaceSystemColorSettings();
	t_colors . hilite_color . red = 0x0000;
	t_colors . hilite_color . green = 0x7878;
	t_colors . hilite_color . blue = 0xD7D7;
	t_colors . accent_color = t_colors . hilite_color;
	OXTInterfaceChangeSystemColors(t_colors);

	return
		OXTEmscriptenJSInitialize() &&
		OXTEmscriptenEventInitialize() &&
		OXTEmscriptenViewInitialize() &&
        OXTEmscriptenLibUrlInitialize() &&
        OXTEmscriptenDCInitialize();
}


Boolean
OXTScreenDC::close(Boolean force)
{
	OXTEmscriptenDCFinalize();
	OXTEmscriptenViewFinalize();
	OXTEmscriptenEventFinalize();
    OXTEmscriptenLibUrlFinalize();
    OXTEmscriptenJSFinalize();

	return true;
}

/* ================================================================
 * Window management
 * ================================================================ */

/* OXT-Beyond: "start using font file": the font of a file in the engine's
 * file system is used by name, as on the desktop. A page has no fonts but
 * its own, so "globally" makes no difference here. */
bool
OXTScreenDC::loadfont(OXTStringRef p_path, bool p_globally, void*& r_loaded_font_handle)
{
	return OXTEmscriptenCustomFontLoadFile(p_path, r_loaded_font_handle);
}

/* OXT-Beyond: "stop using font file" */
bool
OXTScreenDC::unloadfont(OXTStringRef p_path, bool p_globally, void *p_loaded_font_handle)
{
	return OXTEmscriptenCustomFontUnloadFile(p_loaded_font_handle);
}

uintptr_t
OXTScreenDC::dtouint(Drawable p_window)
{
	return reinterpret_cast<uint32_t>(p_window);
}

Boolean
OXTScreenDC::uinttowindow(uintptr_t p_uint, Window &r_window)
{
	r_window = reinterpret_cast<Window>(p_uint);
	return True;
}

void *OXTScreenDC::GetNativeWindowHandle(Window p_window)
{
    return (void*)dtouint(p_window);
}

/* ================================================================
 * Display management
 * ================================================================ */

bool OXTScreenDC::platform_getdisplays(bool p_effective, OXTDisplayList& x_displays)
{
	OXTRectangle t_rect = OXTEmscriptenGetDisplayRect();
	x_displays . add(t_rect, t_rect, emscripten_get_device_pixel_ratio());
	return true;
}

/* ================================================================
 * Event loop
 * ================================================================ */

/* OXT-Beyond: when the browser last had a turn, the time a yield to it
 * came back (every yield of the engine is in OXTScreenDC::wait), and how
 * long a wait may go on running the engine after it before it gives the
 * browser one: a frame at 60 frames a second. */
static real64_t s_browser_turn_time = 0.0;
static const real64_t kOXTEmscriptenFrameInterval = 1.0 / 60.0;

/* Returns true if quit is requested, or if the engine cannot yield. */
Boolean
OXTScreenDC::wait(real64_t p_duration,
                 Boolean p_allow_dispatch,
                 Boolean p_accept_any_event)
{
	/* Waits nest as on the desktop: the engine yields to the browser
	 * with Asyncify, which can save the stack from inside any handler.
	 * It cannot while JavaScript has called into the engine (a handler
	 * that the page calls, or a resume hook); a wait there returns at
	 * once, as aborted, as every inner wait did in LiveCode's HTML5
	 * engine (the Emterpreter could only yield from the main loop). */
	if (!OXTEmscriptenAsyncCanYield())
	{
		return true;
	}

	p_duration = OXTMax(p_duration, 0.0);

	/* We allow p_duration to be infinite, but only if
	 * p_accept_any_event is set. */
	OXTAssert(isfinite(p_duration) || p_accept_any_event);

	OXTDeletedObjectsEnterWait(p_allow_dispatch);
	++m_wait_depth;

	real64_t t_current_time = clocktime();
	real64_t t_exit_time = t_current_time + p_duration;
	real64_t t_event_time = t_exit_time;

	bool t_first = true;
	bool t_done = false;
	bool t_yielded = false;

	while (!t_done && !OXTEngineIsQuitting())
	{
		/* If more than one iteration through the wait loop is needed
		 * (i.e. doing the work that was already queued didn't take
		 * long enough), wait for a timeout. */
		if (!t_first)
		{
			/* Update estimate of time remaining */
			t_current_time = clocktime();

			real64_t t_sleep_time = OXTMin(t_event_time - t_current_time,
			                              t_exit_time - t_current_time);

			/* Check if the requested wait duration has already
			 * elapsed. A pending message that fell due while the
			 * engine handled the last one does not end the wait, as
			 * it does not on the desktop: it is handled next (a wait
			 * that ended on it lost the message, when the browser ran
			 * the engine's timer late). */
			if (!t_done)
			{
				t_done = (t_exit_time - t_current_time <= 0);
			}

			/* OXT-Beyond: a wait that is over without having yielded
			 * (one of 0 ms, or one whose messages took longer than it
			 * lasts) still gives the browser a turn, and then handles
			 * what came in during it, when a frame or more has gone by
			 * since the browser's last turn. The page shows its canvas
			 * and gets its events only between the engine's turns, so
			 * an animation that waited 0 ms between its frames ("wait 0
			 * milliseconds with messages") showed nothing until it
			 * ended, though one that waited 0.1 ms animated, and a loop
			 * of such waits never saw a click; a desktop engine shows
			 * what was drawn and takes the user's clicks during any
			 * wait (OpenXTalkPaul, openxtalk.org p=26041). At most one
			 * turn a frame, so a loop of such waits slows little. */
			if (t_done && !t_yielded &&
			    t_current_time - s_browser_turn_time >= kOXTEmscriptenFrameInterval)
			{
				t_done = false;
				t_sleep_time = 0.0;
			}

			/* There's still some waiting required, so give up running the
			 * engine for now and wait for an event or timeout from the
			 * browser: no time at all if a message is due, which keeps
			 * the page answering while the messages run */
			if (!t_done)
			{
				t_yielded = true;
				if (OXTEmscriptenAsyncYield(OXTMax(t_sleep_time, 0.0)))
				{
					t_done = p_accept_any_event;
				}
				OXTEmscriptenAsyncYielded();
				s_browser_turn_time = clocktime();
			}

			/* Update the times based on the result of the yield */
			t_current_time = clocktime();
		}

		if (!t_done)
		{
			DoRunloopActions();

			/* OXT-Beyond: the property listeners' propertyChanged and
			 * mainStacksChanged, as each desktop engine's wait sends
			 * them before its pending messages (OXTModeQueueEvents;
			 * nothing in a standalone). The web IDE's engine never sent
			 * them, so the IDE never heard that a property had changed:
			 * the Inspector went on showing a colour that Reset to
			 * default had taken away, until its window was closed
			 * (LittleNemo, openxtalk.org p=25968 and p=25970) */
			OXTModeQueueEvents();
		}

		/* Dispatch pending engine messages */
		t_event_time = t_exit_time;

		if (!t_done &&
		    handlepending(t_current_time, t_event_time, p_allow_dispatch))
		{
			t_done = p_accept_any_event;
		}

		/* Dispatch queued incoming system events */
		if (!t_done &&
		    p_allow_dispatch && OXTEventQueueDispatch())
		{
			t_done = p_accept_any_event;
		}

		/* Redraw the screen */
		OXTRedrawUpdateScreen();

		t_first = false;
	}

	--m_wait_depth;
	OXTDeletedObjectsLeaveWait(p_allow_dispatch);

	return OXTEngineIsQuitting();
}

/* ================================================================
 * Ask/answer
 * ================================================================ */

// These functions are implemented in javascript (em-dialog.js)
extern "C" int32_t OXTEmscriptenDialogShowAlert(const unichar_t* p_message, size_t p_message_length);
extern "C" bool OXTEmscriptenDialogShowConfirm(const unichar_t* p_message, size_t p_message_length);
extern "C" int32_t OXTEmscriptenDialogShowPrompt(const unichar_t* p_message, size_t p_message_length, const unichar_t* p_default, size_t p_default_length, unichar_t** r_result, size_t* r_result_length);

int32_t
OXTScreenDC::popupanswerdialog(OXTStringRef *p_buttons, uint32_t p_button_count, uint32_t p_type, OXTStringRef p_title, OXTStringRef p_message, bool p_blocking)
{
    /* A dialog of the page, with its title, icon and buttons, when the
     * engine can wait for it. The answer command passes the type
     * kOXTAnswerDialogTypePlain for no icon. */
    uint32_t t_icon = 0;
    if (p_type <= kOXTAnswerDialogTypeError)
        t_icon = p_type + 1;

    OXTStringRef t_ok = OXTSTR("OK");
    OXTStringRef *t_buttons = p_buttons;
    uint32_t t_button_count = p_button_count;
    if (t_button_count == 0)
    {
        t_buttons = &t_ok;
        t_button_count = 1;
    }

    int32_t t_button;
    if (OXTEmscriptenShowDialog(kOXTEmscriptenDialogKindAnswer, t_icon, p_title, p_message, t_buttons, t_button_count, kOXTEmptyString, t_button, nil))
    {
        if (t_button >= int32_t(p_button_count))
            return p_button_count == 0 ? 0 : -1;
        return t_button;
    }

    /* Otherwise the browser's own alert() or confirm(), which block the
     * page until they are answered. */

    // Default to returning an unsuccessful result
    int32_t t_result = -1;
    
    // We need to have a UTF-16 string pointer for the message string. The other
    // parameters are not supported by the JavaScript built-in dialogues.
    OXTAutoStringRefAsUTF16String t_message_u16;
    t_message_u16.Lock(p_message);
    
    switch (p_button_count)
    {
		case 0:
			// If no buttons specified, assume that an "OK" button is fine
        case 1:
            // Only one button - treat it as an "OK" button
            t_result = OXTEmscriptenDialogShowAlert(t_message_u16.Ptr(), t_message_u16.Size());
            break;
            
        case 2:
            // Two buttons - treat it as an "OK"/"Cancel" button pair
            {
                int32_t t_ok_button = 0, t_cancel_button = 1;
                // check order of ok/cancel
                if (OXTStringIsEqualToCString(p_buttons[1], "ok", kOXTStringOptionCompareCaseless) ||
                    OXTStringIsEqualToCString(p_buttons[0], "cancel", kOXTStringOptionCompareCaseless))
                {
                    t_ok_button = 1;
                    t_cancel_button = 0;
                }
                
                if (OXTEmscriptenDialogShowConfirm(t_message_u16.Ptr(), t_message_u16.Size()))
                    t_result = t_ok_button;
                else
                    t_result = t_cancel_button;
            }
            break;
            
        default:
            // Not supported
            break;
    }
    
    return t_result;
}

bool
OXTScreenDC::popupaskdialog(uint32_t p_type, OXTStringRef p_title, OXTStringRef p_message, OXTStringRef p_initial, bool p_hint, OXTStringRef& r_result)
{
    /* A dialog of the page, when the engine can wait for it; ask
     * password's field shows dots for what is typed. */
    OXTStringRef t_buttons[2] = { OXTSTR("Cancel"), OXTSTR("OK") };
    int32_t t_button;
    OXTAutoStringRef t_text;
    if (OXTEmscriptenShowDialog(p_type == AT_PASSWORD ? kOXTEmscriptenDialogKindPassword : kOXTEmscriptenDialogKindAsk,
                               p_hint ? 1 : 0, p_title, p_message, t_buttons, 2,
                               p_initial, t_button, &(&t_text)))
    {
        if (t_button != 1)
            return false;
        r_result = OXTValueRetain(*t_text);
        return true;
    }

    /* Otherwise the browser's own prompt() */
    OXTAutoStringRefAsUTF16String t_message_u16;
    OXTAutoStringRefAsUTF16String t_default_u16;
    t_message_u16.Lock(p_message);
    t_default_u16.Lock(p_initial != nil ? p_initial : kOXTEmptyString);
    
    unichar_t* t_result;
    size_t t_result_length;
    if (!OXTEmscriptenDialogShowPrompt(t_message_u16.Ptr(), t_message_u16.Size(), t_default_u16.Ptr(), t_default_u16.Size(), &t_result, &t_result_length))
    {
        return false;
    }
    
    OXTStringCreateWithBytesAndRelease((byte_t*)t_result, t_result_length, kOXTStringEncodingUTF16, false, r_result);
    return true;
}

bool
OXTScreenDC::hasfeature(OXTPlatformFeature p_feature)
{
	switch (p_feature)
	{
	/* answer file, answer folder, ask file and answer color use the
	 * page's dialogs and the browser's file picker (OXTA_file ... in
	 * em-osspec-misc.cpp) */
	case PLATFORM_FEATURE_OS_FILE_DIALOGS:
	case PLATFORM_FEATURE_OS_COLOR_DIALOGS:
		return true;
	/* OXT-Beyond: answer printer and answer page setup are the browser's
	 * print dialog, which opens when the pages print (em-printer.cpp) */
	case PLATFORM_FEATURE_OS_PRINT_DIALOGS:
		return true;
	default:
		return false;
	}
}

/* OXT-Beyond: the browser prints the pages (em-printer.cpp) */
OXTPrinter *
OXTScreenDC::createprinter(void)
{
	return OXTEmscriptenPrinterCreate();
}

/* OXT-Beyond: an unlocked field has the keyboard focus (or lost it), as
 * on a phone, where its keyboard then comes up (or goes away): a touch
 * screen's keyboard comes up when the touch that focused it ends */
void
OXTScreenDC::activateIME(Boolean p_activate)
{
	OXTEmscriptenSetTextInput(p_activate);
}

/* ================================================================
 * Cursors
 * ================================================================ */

// Implemented in em-dc.js
extern "C" uint32_t OXTEmscriptenCreateStandardCursor(uint32_t p_index);
extern "C" uint32_t OXTEmscriptenCreateCustomCursor(const void *p_pixels, uint32_t p_width, uint32_t p_height, uint32_t p_stride, int32_t p_xhot, int32_t p_yhot);
extern "C" void OXTEmscriptenFreeCursor(uint32_t p_cursor);

static OXTCursorRef
OXTEmscriptenNewCursor(uint32_t p_id)
{
	OXTCursorRef t_cursor = new (nothrow) OXTCursor;
	if (t_cursor == nil)
	{
		OXTEmscriptenFreeCursor(p_id);
		return nil;
	}
	t_cursor->id = p_id;
	return t_cursor;
}

void
OXTScreenDC::resetcursors()
{
	// Make sure no stacks reference one of the standard cursors
	OXTdispatcher -> clearcursors();

	/* Browsers show colour cursors with alpha, up to 128 pixels square */
	OXTCursorSupport t_support;
	t_support . largest = 128;
	t_support . alpha = t_support . color = true;
	t_support . black_and_white = false;
	OXTCursorsSetSupport(t_support);

	for (uindex_t i = 0; i < PI_NCURSORS; i++)
	{
		OXTCursorsSetStandard(i, nil);

		/* The stacks' cursor images (ids 1 to 28), if any, as on the
		 * desktop; else the browser's cursors */
		OXTImage *t_image = (OXTImage *)OXTdispatcher->getobjid(CT_IMAGE, i);
		OXTCursorRef t_cursor = nil;
		if (t_image != nil)
			t_cursor = t_image->createcursor();
		if (t_cursor == nil)
			t_cursor = OXTEmscriptenNewCursor(OXTEmscriptenCreateStandardCursor(i));
		OXTCursorsSetStandard(i, t_cursor);
	}
}

OXTCursorRef
OXTScreenDC::createcursor(OXTImageBitmap *p_image, int2 p_xhot, int2 p_yhot)
{
	if (p_image == nil)
		return nil;

	return OXTEmscriptenNewCursor(OXTEmscriptenCreateCustomCursor(p_image->data, p_image->width, p_image->height, p_image->stride, p_xhot, p_yhot));
}

void
OXTScreenDC::freecursor(OXTCursorRef c)
{
	if (c == nil)
		return;

	OXTEmscriptenFreeCursor(c->id);
	delete c;
}

/* ================================================================
 * Beep
 * ================================================================ */

// Implemented in em-dc.js
extern "C" void OXTEmscriptenBeep(int32_t p_pitch, int32_t p_duration, int32_t p_loudness);

void
OXTScreenDC::beep()
{
	OXTEmscriptenBeep(m_beep_pitch, m_beep_duration, m_beep_loudness);
}

void
OXTScreenDC::getbeep(uint4 p_property, int4& r_value)
{
	switch (p_property)
	{
	case P_BEEP_LOUDNESS:
		r_value = m_beep_loudness;
		break;
	case P_BEEP_PITCH:
		r_value = m_beep_pitch;
		break;
	case P_BEEP_DURATION:
		r_value = m_beep_duration;
		break;
	default:
		r_value = 0;
		break;
	}
}

/* -1 restores the default, as on the desktop */
void
OXTScreenDC::setbeep(uint4 p_property, int4 p_value)
{
	switch (p_property)
	{
	case P_BEEP_LOUDNESS:
		m_beep_loudness = p_value < 0 ? kOXTEmscriptenBeepLoudness : OXTMin(p_value, 100);
		break;
	case P_BEEP_PITCH:
		m_beep_pitch = p_value < 0 ? kOXTEmscriptenBeepPitch : p_value;
		break;
	case P_BEEP_DURATION:
		m_beep_duration = p_value < 0 ? kOXTEmscriptenBeepDuration : p_value;
		break;
	}
}

/* ================================================================
 * Screen depth
 * ================================================================ */

/* The page's canvas holds 32 bits a pixel (em-dc.h) */
uint2
OXTScreenDC::getdepth()
{
	return 32;
}

/* ================================================================
 * Keyboard state
 * ================================================================ */

// Implemented in em-event.js
extern "C" uint32_t OXTEmscriptenGetModifierKeys(void);
extern "C" uint32_t OXTEmscriptenGetKeysDown(uint32_t *r_codes, uint32_t p_max);

/* As on the desktop, the keys that are down now: the page's latest key,
 * mouse or wheel event says, and the browser tells a page nothing more */
uint2
OXTScreenDC::querymods()
{
	if (lockmods)
	{
		return OXTInputGetModifiers();
	}

	uint32_t t_keys = OXTEmscriptenGetModifierKeys();
	uint2 t_state = 0;
	if ((t_keys & 1) != 0)
		t_state |= MS_SHIFT;
	if ((t_keys & 2) != 0)
		t_state |= MS_MOD1;
	if ((t_keys & 4) != 0)
		t_state |= MS_CONTROL;
	if ((t_keys & 8) != 0)
		t_state |= MS_MOD2;
	if ((t_keys & 16) != 0)
		t_state |= MS_CAPS_LOCK;

	return t_state;
}

bool
OXTScreenDC::getkeysdown(OXTListRef& r_list)
{
	uint32_t t_codes[32];
	uint32_t t_count = OXTEmscriptenGetKeysDown(t_codes, 32);

	OXTAutoListRef t_list;
	if (!OXTListCreateMutable(',', &t_list))
	{
		return false;
	}

	for (uint32_t i = 0; i < t_count && i < 32; i++)
	{
		if (!OXTListAppendUnsignedInteger(*t_list, t_codes[i]))
		{
			return false;
		}
	}

	return OXTListCopy(*t_list, r_list);
}

void
OXTScreenDC::update_mouse_press_state(OXTMousePressState p_state, int32_t p_button)
{
	// track mouse button pressed state
	/* NOTE - assumes there are no more than 32 mouse buttons */
	if (p_button < 32)
	{
		if (p_state == kOXTMousePressStateDown)
			m_mouse_button_state |= 1UL << p_button;
		else if (p_state == kOXTMousePressStateUp)
			m_mouse_button_state &= ~(1UL << p_button);
	}
}

bool
OXTScreenDC::update_mouse_position(const OXTPoint &p_position, OXTStack *p_stack)
{
	/* OXT-Beyond: the same position in another stack is news to that
	 * stack: the mouse went from one stack's window to another's, and the
	 * events that say so are at one point (mouseleave, then mouseenter) */
	bool t_changed = !OXTPointIsEqual(m_mouse_position, p_position) ||
		p_stack != m_mouse_stack;
	
	m_mouse_position = p_position;

	/* OXT-Beyond: a drag follows the mouse itself (dodragdrop()), and the
	 * stacks get the position after it, whatever it is */
	if (drag_mouse_position())
	{
		m_mouse_stack = nil;
		return false;
	}

	m_mouse_stack = p_stack;
	
	return t_changed;
}

/* OXT-Beyond: the page's events reach the engine only while it waits, so
 * a script that asks about the mouse again and again without waiting (a
 * "repeat while the mouse is down" loop) waits a little each time, as the
 * Linux and Windows engines do when it asks again within 9 ms (lnxdce.cpp,
 * w32dce.cpp): the button going up and where the mouse is come in, and the
 * stacks are drawn, but no message is sent. Before, such a loop never saw
 * the button go up, and the page stopped answering. A handler that the
 * page calls cannot wait, and gets what the engine knows. */
static bool
OXTEmscriptenWaitForMouse(real64_t &x_last_time)
{
	real64_t t_interval = 9.0 / 1000.0;
	real64_t t_time = OXTscreen->clocktime();
	bool t_quit = false;
	if (t_time - x_last_time < t_interval && OXTEmscriptenAsyncCanYield())
		t_quit = OXTscreen->wait(t_interval, False, False);
	x_last_time = t_time;
	return t_quit;
}

Boolean
OXTScreenDC::getmouse(uint2 p_button, Boolean& r_abort)
{
	static real64_t s_last_time = 0.0;
	r_abort = OXTEmscriptenWaitForMouse(s_last_time);
	if (r_abort)
		return False;

	// return recorded mouse button state
	if (p_button < 32)
		return (m_mouse_button_state & (1 << p_button)) != 0;

	return false;
}

/* OXT-Beyond: whether the mouse was clicked, and the click not yet sent
 * to the stacks: the click is taken from the event queue, as the Windows
 * engine takes it when it draws its windows itself (w32dce.cpp). Before,
 * the mouseClick was always false on the web, so "wait until the
 * mouseClick" never ended. */
Boolean
OXTScreenDC::getmouseclick(uint2 p_button, Boolean& r_abort)
{
	static real64_t s_last_time = 0.0;
	r_abort = OXTEmscriptenWaitForMouse(s_last_time);
	if (r_abort)
		return False;

	return OXTEventQueueGetMouseClick(p_button);
}

void
OXTScreenDC::platform_querymouse(int16_t& r_x, int16_t& r_y)
{
    // There is no asynchronous mouse position in Emscripten; just whatever the
    // browser has told us about.
    r_x = m_mouse_position.x;
    r_y = m_mouse_position.y;
}

/* ================================================================
 * Drag and drop
 * ================================================================ */

/* OXT-Beyond: drag and drop between the stacks in the page, as the
 * desktop engines have it between their windows. A drag starts when the
 * mouse moves dragDelta points with a button down (eventdispatch.cpp), and
 * the dragStart handler puts what it carries on the dragboard; the drag
 * then follows the mouse here, as a desktop's drag loop does
 * (lnxdnd.cpp): the stack under the pointer gets dragEnter, dragMove
 * and dragLeave, and the one under it when the button goes up gets
 * dragDrop, then the source dragEnd. The page draws the drag's image
 * under the pointer, and a cursor that says what a drop there would do.
 * What the drag carries stays in the engine: the browser's own drag and
 * drop, to other pages and applications, is not the engine's. What they
 * drag can be dropped on a stack, though (below). */

/* Why a drag was cancelled (LiveCodeEvents.kDragCancel*, em-event.js) */
enum
{
	kOXTEmscriptenDragCancelNone,
	kOXTEmscriptenDragCancelEscape,
	kOXTEmscriptenDragCancelLost,
};

// Implemented in em-event.js
extern "C" void OXTEmscriptenDragBegin(const void *p_pixels, uint32_t p_width, uint32_t p_height, uint32_t p_stride, int32_t p_xoffset, int32_t p_yoffset);
extern "C" uint32_t OXTEmscriptenDragGetTarget(int32_t *r_x, int32_t *r_y);
extern "C" uint32_t OXTEmscriptenDragGetCancel(void);
extern "C" void OXTEmscriptenDragSetAction(uint32_t p_action);
extern "C" void OXTEmscriptenDragEnd(void);

/* The window that the pointer is over, if it is a stack's, and where in
 * it the pointer is */
static Window
OXTEmscriptenDragTarget(OXTPoint &r_location)
{
	int32_t t_x = 0, t_y = 0;
	Window t_window = reinterpret_cast<Window>(OXTEmscriptenDragGetTarget(&t_x, &t_y));
	if (t_window != nil && OXTdispatcher->findstackd(t_window) == nil)
		t_window = nil;

	r_location = OXTPointMake(t_x, t_y);
	return t_window;
}

/* What a drop does: the stack's choice, made one that the source allows,
 * as on Windows (CDropTarget::DragOver(), w32dnd.cpp): a move or a link
 * that it does not allow is a copy */
static OXTDragAction
OXTEmscriptenDragAllowedAction(OXTDragAction p_action, OXTDragActionSet p_allowed_actions)
{
	if ((p_action == DRAG_ACTION_MOVE || p_action == DRAG_ACTION_LINK) &&
	    (p_allowed_actions & p_action) == 0)
		return DRAG_ACTION_COPY;
	return p_action;
}

/* A web standalone starts a drag as the desktop engines do (w32-mouse.cpp,
 * mac-mouse.mm): when the mouse has moved dragDelta points from where a
 * button went down, while it is still down. The page then follows the drag
 * (dodragdrop()). */
void
OXTScreenDC::queuedmousedown(void)
{
	m_drag_click = false;
}

void
OXTScreenDC::queuedmousemove(bool p_menu_is_open)
{
	if (!p_menu_is_open && OXTInputGetButtons() != 0 && !m_drag_click &&
		OXTInputGetMouseStack() != nil && OXTInputGetClickStack() == OXTInputGetMouseStack() &&
		(OXTU_abs(OXTInputGetMouseX() - OXTInputGetClickX()) >= OXTInterfacePointerSettings() . drag_delta ||
		 OXTU_abs(OXTInputGetMouseY() - OXTInputGetClickY()) >= OXTInterfacePointerSettings() . drag_delta))
	{
		m_drag_click = true;
		OXTdispatcher -> wmdrag(OXTInputGetMouseStack() -> getwindow());
	}
}

OXTDragAction
OXTScreenDC::dodragdrop(Window w,
                       OXTDragActionSet p_allowed_actions,
                       OXTImage *p_image,
                       const OXTPoint *p_image_offset)
{
	/* The drag waits for the page's events, which the engine cannot do in
	 * a handler that the page called (wait()). The button that started it
	 * is still down, unless it went up while dragStart ran. */
	if (!OXTEmscriptenAsyncCanYield() ||
	    m_drag_state != kOXTEmscriptenDragStateNone ||
	    m_mouse_button_state == 0)
	{
		return DRAG_ACTION_NONE;
	}

	/* The drag's image follows the pointer, which is dragImageOffset from
	 * its top left */
	OXTImageBitmap *t_bitmap = nil;
	if (p_image != nil && !p_image->lockbitmap(t_bitmap, true))
		t_bitmap = nil;
	OXTEmscriptenDragBegin(t_bitmap != nil ? t_bitmap->data : nil,
	                      t_bitmap != nil ? t_bitmap->width : 0,
	                      t_bitmap != nil ? t_bitmap->height : 0,
	                      t_bitmap != nil ? t_bitmap->stride : 0,
	                      p_image_offset != nil ? p_image_offset->x : 0,
	                      p_image_offset != nil ? p_image_offset->y : 0);
	if (t_bitmap != nil)
		p_image->unlockbitmap(t_bitmap);

	/* The drag has the mouse now: the press that started it is over for
	 * the stacks, as on a Mac (OXTMacPlatformSyncMouseBeforeDragging(),
	 * mac-mouse.mm), and its button going up drops what the drag carries */
	OXTInputSetButtons(0);
	m_drag_state = kOXTEmscriptenDragStateDragging;

	uint16_t t_old_modifiers = OXTInputGetModifiers();

	Window t_over = nil;
	OXTDragAction t_action = DRAG_ACTION_NONE;
	for (;;)
	{
		/* Escape cancels the drag, as on the desktop, and so does the page
		 * losing the mouse (when it may not hear the button go up) */
		uint32_t t_cancel = OXTEmscriptenDragGetCancel();
		if (t_cancel != kOXTEmscriptenDragCancelNone)
		{
			if (m_drag_state == kOXTEmscriptenDragStateDragging &&
			    t_cancel == kOXTEmscriptenDragCancelEscape)
				m_drag_state = kOXTEmscriptenDragStateCancelled;
			else if (m_drag_state == kOXTEmscriptenDragStateDragging ||
			         m_drag_state == kOXTEmscriptenDragStateDropped)
				m_drag_state = kOXTEmscriptenDragStateAborted;
		}

		if (OXTEngineIsQuitting() ||
		    m_drag_state == kOXTEmscriptenDragStateCancelled ||
		    m_drag_state == kOXTEmscriptenDragStateAborted)
		{
			break;
		}

		/* The drag leaves the stack that it was over for the one under
		 * the pointer now, which says what a drop there would do (as the
		 * modifier keys can change it, they are the keys down now, as in
		 * a desktop's drag loop) */
		OXTInputSetModifiers(querymods());

		OXTPoint t_location;
		Window t_window = OXTEmscriptenDragTarget(t_location);
		if (t_window != t_over)
		{
			if (t_over != nil)
				OXTdispatcher->wmdragleave(t_over);
			t_over = t_window;
			if (t_over != nil)
				OXTdispatcher->wmdragenter(t_over);
		}

		t_action = DRAG_ACTION_NONE;
		if (t_over != nil)
			t_action = OXTEmscriptenDragAllowedAction(OXTdispatcher->wmdragmove(t_over, t_location.x, t_location.y),
			                                         p_allowed_actions);
		OXTEmscriptenDragSetAction(t_action);

		/* The button went up where the pointer is now */
		if (m_drag_state != kOXTEmscriptenDragStateDragging)
			break;

		/* Wait for the mouse to move or its button to go up. Only the
		 * engine's own timers run meanwhile (a field scrolls as a drag
		 * nears its edge), as in a desktop's drag loop. */
		if (wait(60.0, False, True))
			break;
	}

	/* The stack under the pointer takes the drop, if it takes one at all;
	 * otherwise the drag leaves it */
	OXTDragAction t_result = DRAG_ACTION_NONE;
	if (t_over != nil)
	{
		if (m_drag_state == kOXTEmscriptenDragStateDropped &&
		    t_action != DRAG_ACTION_NONE)
			t_result = OXTEmscriptenDragAllowedAction(OXTdispatcher->wmdragdrop(t_over),
			                                         p_allowed_actions);
		else
			OXTdispatcher->wmdragleave(t_over);
	}

	OXTEmscriptenDragEnd();
	OXTInputSetModifiers(t_old_modifiers);

	/* After Escape, the drag has the mouse until its button goes up
	 * (drag_mouse_press()) */
	if (m_drag_state != kOXTEmscriptenDragStateCancelled)
		m_drag_state = kOXTEmscriptenDragStateNone;

	/* The mouse's events are the stacks' again, from the stack where the
	 * drag ended, as on the desktop when a drag is over */
	OXTPoint t_location;
	Window t_window = OXTEmscriptenDragTarget(t_location);
	if (t_window != nil)
	{
		OXTStack *t_stack = OXTdispatcher->findstackd(t_window);
		OXTEventQueuePostMouseFocus(t_stack, OXTInputGetEventTime(), true);
		OXTEventQueuePostMousePosition(t_stack, OXTInputGetEventTime(), OXTInputGetModifiers(),
		                              t_location.x, t_location.y);
	}

	return t_result;
}

bool
OXTScreenDC::drag_mouse_position(void)
{
	return m_drag_state == kOXTEmscriptenDragStateDragging ||
		m_drag_state == kOXTEmscriptenDragStateCancelled;
}

bool
OXTScreenDC::drag_mouse_press(OXTMousePressState p_state)
{
	switch (m_drag_state)
	{
	case kOXTEmscriptenDragStateDragging:
		/* The button went up, or the browser cancelled the touch that was
		 * the mouse */
		if (p_state == kOXTMousePressStateUp)
			m_drag_state = kOXTEmscriptenDragStateDropped;
		else if (p_state == kOXTMousePressStateRelease)
			m_drag_state = kOXTEmscriptenDragStateAborted;
		return true;

	case kOXTEmscriptenDragStateCancelled:
		/* The drag that Escape cancelled is over when the button goes up;
		 * a press that comes first (the button went up away from the
		 * page) is the stacks' */
		m_drag_state = kOXTEmscriptenDragStateNone;
		return p_state != kOXTMousePressStateDown;

	default:
		return false;
	}
}

/* ----------------------------------------------------------------
 * Drops from outside the page
 * ---------------------------------------------------------------- */

/* OXT-Beyond: files and folders, text and HTML dragged from another page
 * or application can be dropped on a stack (em-event.js). The browser
 * shows what such a drag carries only when it is dropped, so the stack
 * under the pointer hears of the drag then, as one that ends there would
 * on the desktop (CDropTarget::Drop(), w32dnd.cpp): dragEnter and
 * dragMove, then dragDrop if it takes the drop, dragLeave if it does not.
 * The files and folders are copied into /uploads first, as the files that
 * the user picks are, and the dragData["files"] has their copies' paths. */

// Implemented in em-event.js
extern "C" bool OXTEmscriptenDropIsPending(uint32_t p_drop);
extern "C" bool OXTEmscriptenDropGetFiles(uint32_t p_drop, unichar_t **r_paths, size_t *r_length);
extern "C" void OXTEmscriptenDropRelease(uint32_t p_drop);

/* Puts <p_string> (if any) on the dragboard, as the representation
 * <p_type>: returns true if it did */
static bool
OXTEmscriptenDropAdd(OXTEmscriptenRawClipboard *p_board, OXTRawClipboardKnownType p_type, OXTStringRef p_string)
{
	OXTAutoDataRef t_data;
	return p_string != nil && !OXTStringIsEmpty(p_string) &&
		OXTStringEncode(p_string, kOXTStringEncodingUTF8, false, &t_data) &&
		p_board->AddExternalData(p_type, *t_data);
}

class OXTEmscriptenDropEvent: public OXTCustomEvent
{
public:
	/* Takes <p_text> and <p_html>, which may be nil. <p_drop> is the
	 * page's drop whose files and folders are being copied, or 0. */
	OXTEmscriptenDropEvent(Window p_window, uint32_t p_time, uint32_t p_modifiers,
	                      int32_t p_x, int32_t p_y,
	                      OXTStringRef p_text, OXTStringRef p_html, uint32_t p_drop)
		: m_window(p_window), m_time(p_time), m_modifiers(p_modifiers),
		  m_x(p_x), m_y(p_y), m_text(p_text), m_html(p_html), m_drop(p_drop)
	{
	}

	virtual void Destroy(void)
	{
		OXTValueRelease(m_text);
		OXTValueRelease(m_html);
		if (m_drop != 0)
			OXTEmscriptenDropRelease(m_drop);
		delete this;
	}

	virtual void Dispatch(void)
	{
		/* The files are copied first. The stacks' other events wait
		 * meanwhile, as they do in a drag. */
		while (m_drop != 0 && !OXTEngineIsQuitting() && OXTEmscriptenDropIsPending(m_drop))
		{
			if (OXTscreen->wait(60.0, False, True))
				break;
		}

		OXTAutoStringRef t_files;
		if (m_drop != 0)
		{
			unichar_t *t_paths = nil;
			size_t t_length = 0;
			if (!OXTEmscriptenDropIsPending(m_drop) &&
			    OXTEmscriptenDropGetFiles(m_drop, &t_paths, &t_length) &&
			    !OXTStringCreateWithCharsAndRelease(t_paths, t_length, &t_files))
			{
				free(t_paths);
			}
			OXTEmscriptenDropRelease(m_drop);
			m_drop = 0;
		}

		/* The drop is over a stack's window, not one under a modal dialog,
		 * and no drag is going on */
		OXTStack *t_stack = OXTdispatcher->findstackd(m_window);
		if (OXTEngineIsQuitting() || t_stack == nil || !OXTEmscriptenStackTakesEvents(t_stack) ||
		    OXTDragDropIsSource() || OXTDragDropIsTarget())
			return;

		/* The dragboard has what was dropped, as a drag from another
		 * application has */
		OXTClipboard::GetSystemDragboard()->Clear();
		OXTEmscriptenRawClipboard *t_board =
			static_cast<OXTEmscriptenRawClipboard *>(OXTClipboard::GetSystemDragboard()->GetRawClipboard());
		t_board->BeginExternalData();
		bool t_carries = false;
		if (OXTEmscriptenDropAdd(t_board, kOXTRawClipboardKnownTypeUTF8, m_text))
			t_carries = true;
		if (OXTEmscriptenDropAdd(t_board, kOXTRawClipboardKnownTypeHTML, m_html))
			t_carries = true;
		if (OXTEmscriptenDropAdd(t_board, kOXTRawClipboardKnownTypeFileURLList, *t_files))
			t_carries = true;
		if (!t_carries)
		{
			OXTClipboard::GetSystemDragboard()->Clear();
			return;
		}

		uint16_t t_old_modifiers = OXTInputGetModifiers();
		OXTInputSetModifiers(m_modifiers);

		/* The pointer comes from outside the window, so the stack works
		 * out what is under it afresh (wmdragmove() does only when the
		 * mouse has moved) */
		if (OXTInputGetMouseStack() != nil)
			OXTInputGetMouseStack()->munfocus();
		OXTInputSetMouseLoc(-MAXINT2, -MAXINT2);

		OXTdispatcher->wmdragenter(m_window);
		if (OXTdispatcher->wmdragmove(m_window, m_x, m_y) != DRAG_ACTION_NONE)
			OXTdispatcher->wmdragdrop(m_window);
		else
			OXTdispatcher->wmdragleave(m_window);

		OXTInputSetModifiers(t_old_modifiers);

		/* The mouse's events are the stack's again, from where the drop
		 * was, as when a drag is over (dodragdrop()) */
		t_stack = OXTdispatcher->findstackd(m_window);
		if (t_stack != nil)
		{
			OXTScreenDC *t_dc = static_cast<OXTScreenDC *>(OXTscreen);
			t_dc->update_mouse_position(OXTEmscriptenWindowToGlobalLoc(t_stack, OXTPointMake(m_x, m_y)), t_stack);
			OXTEventQueuePostMouseFocus(t_stack, m_time, true);
			OXTEventQueuePostMousePosition(t_stack, m_time, m_modifiers, m_x, m_y);
		}
	}

private:
	Window m_window;
	uint32_t m_time;
	uint32_t m_modifiers;
	int32_t m_x, m_y;
	OXTStringRef m_text;
	OXTStringRef m_html;
	uint32_t m_drop;
};

/* Something was dropped from outside the page at <p_x>, <p_y> in the
 * window <p_window> (em-event.js): text, HTML (UTF-8, as on the
 * clipboard) and the drop <p_drop> whose files and folders are being
 * copied into /uploads (0 if none). Takes <p_text> and <p_html>, which
 * may be nil. */
OXT_DLLEXPORT_DEF bool
OXTEmscriptenHandleDrop(uint32_t p_window, uint32_t p_time, uint32_t p_modifiers,
                       int32_t p_x, int32_t p_y,
                       OXTStringRef p_text, OXTStringRef p_html, uint32_t p_drop)
{
	OXTEmscriptenDropEvent *t_event = nil;
	if (OXTStartupHasUI())
		t_event = new (nothrow) OXTEmscriptenDropEvent(reinterpret_cast<Window>(p_window),
		                                              p_time, p_modifiers, p_x, p_y,
		                                              p_text, p_html, p_drop);
	if (t_event == nil)
	{
		OXTValueRelease(p_text);
		OXTValueRelease(p_html);
		if (p_drop != 0)
			OXTEmscriptenDropRelease(p_drop);
		return false;
	}

	if (!OXTEventQueuePostCustom(t_event))
	{
		t_event->Destroy();
		return false;
	}
	return true;
}

/* ================================================================
 * Window frames
 * ================================================================ */

/* OXT-Beyond: the user clicked the close box in the title bar of a stack's
 * window (em-dc.js): the stack hears closeStackRequest and closes unless
 * it handles it, as when the user closes a window on the desktop */
class OXTEmscriptenWindowCloseEvent: public OXTCustomEvent
{
public:
	OXTEmscriptenWindowCloseEvent(Window p_window)
		: m_window(p_window)
	{
	}

	virtual void Destroy(void)
	{
		delete this;
	}

	virtual void Dispatch(void)
	{
		/* Not after the stack's window went, nor while a drag is going
		 * on: the stack might be its source or its target */
		if (OXTEngineIsQuitting() || OXTdispatcher->findstackd(m_window) == nil ||
		    OXTDragDropIsSource() || OXTDragDropIsTarget())
			return;

		OXTdispatcher->wclose(m_window);
	}

private:
	Window m_window;
};

OXT_DLLEXPORT_DEF bool
OXTEmscriptenHandleWindowClose(uint32_t p_window)
{
	OXTEmscriptenWindowCloseEvent *t_event = nil;
	if (OXTStartupHasUI())
		t_event = new (nothrow) OXTEmscriptenWindowCloseEvent(reinterpret_cast<Window>(p_window));
	if (t_event == nil)
		return false;

	if (!OXTEventQueuePostCustom(t_event))
	{
		t_event->Destroy();
		return false;
	}
	return true;
}

/* ================================================================
 * The system's appearance
 * ================================================================ */

/* OXT-Beyond: the web engine said "light" for the systemAppearance whatever
 * the browser's colour scheme, so a stack drew in the light colours in a
 * browser set to dark, while the desktop engines follow the system (Paul,
 * openxtalk.org p=25208; bwmilby p=25615). A page that asks for it, with
 * <meta name="oxt-appearance" content="system"> (the "Appearance" setting
 * of the Standalone Settings' HTML5 pane), now gets the browser's scheme,
 * and the systemAppearanceChanged message when it changes, as the desktop
 * engines do. A page without it, which every page was, keeps "light", so
 * that a stack made for the light colours looks as it did. The colours of
 * each appearance are em-theme.cpp's. */

extern "C" int32_t OXTEmscriptenGetSystemAppearanceIsDark(void);

/* True while a page is printed: it is drawn in the light appearance, as the
 * desktop engines draw theirs (OXTPrinter::DoPrint). The colours are read
 * from the appearance as they are drawn (em-theme.cpp), so this is all */
static bool s_light_appearance_forced = false;

void
OXTScreenDC::getsystemappearance(OXTSystemAppearance &r_appearance)
{
	if (!s_light_appearance_forced && OXTEmscriptenGetSystemAppearanceIsDark() != 0)
		r_appearance = kOXTSystemAppearanceDark;
	else
		r_appearance = kOXTSystemAppearanceLight;
}

bool
OXTScreenDC::forcelightappearance(bool p_force)
{
	bool t_was_forced = s_light_appearance_forced;
	s_light_appearance_forced = p_force;
	return t_was_forced;
}

/* OXT-Beyond: in the dark appearance an arrow was drawn black on the theme's
 * dark face (kOXTWebThemeDarkFace, em-theme.cpp), where it could not be seen:
 * the scroll bars' and the option menus' arrows of the web IDE in a dark
 * browser. The light appearance draws as before. */
bool
OXTScreenDC::haswhitearrowsondark(void)
{
	OXTSystemAppearance t_appearance;
	getsystemappearance(t_appearance);
	return t_appearance == kOXTSystemAppearanceDark;
}

/* Every stack is drawn again in the colours of the new appearance (they are
 * read as the stacks draw), and the current card gets the message, as on
 * the desktop (OXTPlatformHandleSystemAppearanceChanged in desktop.cpp) */
class OXTEmscriptenSystemAppearanceChangedEvent: public OXTCustomEvent
{
public:
	virtual void Destroy(void)
	{
		delete this;
	}

	virtual void Dispatch(void)
	{
		if (OXTEngineIsQuitting())
			return;

		OXTRedrawDirtyScreen();

		/* Sent while the event is handled, as the window close event
		 * sends closeStackRequest, rather than left pending for the wait
		 * loop, which had already read when its next message falls due */
		if (OXTDefaultStackGet() != nil && OXTDefaultStackGet()->getcurcard() != nil)
			OXTDefaultStackGet()->getcurcard()->message(OXTM_system_appearance_changed);
	}
};

extern "C" OXT_DLLEXPORT_DEF bool
OXTEmscriptenHandleSystemAppearanceChanged(void)
{
	OXTEmscriptenSystemAppearanceChangedEvent *t_event = nil;
	if (OXTStartupHasUI())
		t_event = new (nothrow) OXTEmscriptenSystemAppearanceChangedEvent;
	if (t_event == nil)
		return false;

	if (!OXTEventQueuePostCustom(t_event))
	{
		t_event->Destroy();
		return false;
	}
	return true;
}

/* ================================================================
 * Snapshots of the screen
 * ================================================================ */

/* OXT-Beyond: the page's side of snapshots (em-dc.js) */
extern "C" bool OXTEmscriptenSnapshot(int32_t p_left, int32_t p_top, int32_t p_width, int32_t p_height,
                                     int32_t p_out_width, int32_t p_out_height, void *r_pixels);
extern "C" void OXTEmscriptenSnapshotSelectBegin(void);
extern "C" int32_t OXTEmscriptenSnapshotSelectState(int32_t *r_rect, bool p_cancel);

/* OXT-Beyond: a snapshot of the screen, which is the browser's viewport,
 * as the desktop engines take one (import snapshot, export snapshot, the
 * mouseColor): what the stacks' windows show in the rect <r>, of the
 * window <p_window> unless it is 0, at the size <p_size> unless it is nil.
 * The rest of the page, the browser widget's frames and the players'
 * movies, which a page cannot read, are the page's background colour.
 *
 * As on Linux, with no rect and no window (r.x is -32768) the user drags
 * out the rect on the page first, and a click takes the window under it;
 * Escape cancels. A window's empty rect is the whole window. Nil if there
 * is nothing to take, the user cancelled, or the engine cannot wait for
 * the user (in a handler that the page called). */
OXTImageBitmap *
OXTScreenDC::snapshot(OXTRectangle &r, uint4 p_window, OXTStringRef p_display, OXTPoint *p_size)
{
	/* The page is the only display */
	if (p_display != nil && !OXTStringIsEmpty(p_display))
		return nil;

	if (p_window == 0 && r.x == -32768)
	{
		if (!OXTEmscriptenAsyncCanYield())
			return nil;

		OXTEmscriptenSnapshotSelectBegin();
		int32_t t_selected[4] = {0, 0, 0, 0};
		int32_t t_state;
		while ((t_state = OXTEmscriptenSnapshotSelectState(t_selected, false)) == 0)
		{
			if (OXTEngineIsQuitting() || OXTscreen->wait(60.0, False, True))
			{
				t_state = OXTEmscriptenSnapshotSelectState(t_selected, true);
				break;
			}
		}
		if (t_state != 1)
			return nil;

		r = OXTU_make_rect(t_selected[0], t_selected[1],
		                  t_selected[2] - t_selected[0], t_selected[3] - t_selected[1]);
	}

	OXTRectangle t_rect = r;
	if (p_window != 0)
	{
		Window t_window = reinterpret_cast<Window>(p_window);
		if (OXTdispatcher->findstackd(t_window) == nil)
			return nil;

		OXTRectangle t_window_rect = OXTEmscriptenGetWindowRect(p_window);
		if (t_rect.width == 0 || t_rect.height == 0)
			t_rect = OXTU_make_rect(0, 0, t_window_rect.width, t_window_rect.height);
		t_rect.x += t_window_rect.x;
		t_rect.y += t_window_rect.y;
	}

	if (t_rect.width == 0 || t_rect.height == 0)
		return nil;

	uindex_t t_width = t_rect.width;
	uindex_t t_height = t_rect.height;
	if (p_size != nil)
	{
		t_width = OXTMax(p_size->x, 1);
		t_height = OXTMax(p_size->y, 1);
	}

	OXTImageBitmap *t_bitmap = nil;
	if (!OXTImageBitmapCreate(t_width, t_height, t_bitmap))
		return nil;

	/* Its rows are 4 bytes a pixel, as the page writes them */
	if (t_bitmap->stride != t_width * 4 ||
	    !OXTEmscriptenSnapshot(t_rect.x, t_rect.y, t_rect.width, t_rect.height,
	                          t_width, t_height, t_bitmap->data))
	{
		OXTImageFreeBitmap(t_bitmap);
		return nil;
	}

	return t_bitmap;
}
