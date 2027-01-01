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

#ifndef __OXT_EMSCRIPTEN_DC_H__
#define __OXT_EMSCRIPTEN_DC_H__

#include <foundation.h>

#include "globdefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "sysdefs.h"
#include "stack.h"
#include "uidc.h"
#include "eventqueue.h"

OXTUIDC *OXTCreateScreenDC(void);

extern bool OXTEmscriptenDCInitialize();
extern void OXTEmscriptenDCFinalize();

extern "C" void OXTEmscriptenGetDisplayRect(uint32_t *r_left, uint32_t *r_top, uint32_t *r_right, uint32_t *r_bottom);

extern "C" OXTStack *OXTEmscriptenGetStackForWindow(Window p_window);
extern "C" bool OXTEmscriptenHandleMousePress(OXTStack *p_stack, uint32_t p_time, uint32_t p_modifiers, OXTMousePressState p_state, int32_t p_button);
extern "C" bool OXTEmscriptenHandleMousePosition(OXTStack *p_stack, uint32_t p_time, uint32_t p_modifiers, int32_t p_x, int32_t p_y);
extern "C" bool OXTEmscriptenHandleMouseWheel(OXTStack *p_stack, uint32_t p_time, uint32_t p_modifiers, int32_t p_dh, int32_t p_dv);
/* OXT-Beyond: whether a touch screen's keyboard comes up (em-event.js) */
extern "C" void OXTEmscriptenSetTextInput(bool p_active);
/* OXT-Beyond: whether a stack takes the user's mouse and keys (not while a
 * modal dialog is above it) */
extern "C" bool OXTEmscriptenStackIsEnabled(OXTStack *p_stack);
/* OXT-Beyond: whether a stack is open as a menu, which a press neither
 * gives the keyboard nor brings to the front (em-event.js) */
extern "C" bool OXTEmscriptenStackIsMenu(OXTStack *p_stack);
/* OXT-Beyond: the keyboard goes to the stack of the window p_to (to none
 * if 0) when the stacks have it (p_from 0) or the window p_from has it
 * (em-event.js) */
extern "C" void OXTEmscriptenPassKeyboard(uint32_t p_from, uint32_t p_to);
/* OXT-Beyond: something dropped on a stack from outside the page */
extern "C" bool OXTEmscriptenHandleDrop(uint32_t p_window, uint32_t p_time, uint32_t p_modifiers, int32_t p_x, int32_t p_y, OXTStringRef p_text, OXTStringRef p_html, uint32_t p_drop);

/* OXT-Beyond: the frame of a window other than the main stack's, as a
 * desktop gives a window its decorations (OXTWebStackWindow,
 * em-stack.cpp; em-dc.js): none, a title bar, or a palette's narrower
 * one, with a close box or not, and edges that resize the window or not.
 * Each window is in a layer, which the page keeps above the layers before
 * it. */
enum OXTEmscriptenWindowFrame
{
	kOXTEmscriptenWindowFrameNone,
	kOXTEmscriptenWindowFrameTitle,
	kOXTEmscriptenWindowFrameUtility,
};
enum OXTEmscriptenWindowLayer
{
	kOXTEmscriptenWindowLayerNormal,
	kOXTEmscriptenWindowLayerPalette,
	kOXTEmscriptenWindowLayerModal,
	kOXTEmscriptenWindowLayerPopup,
};
extern "C" void OXTEmscriptenSetWindowFrame(uint32_t p_window_id, int32_t p_frame, bool p_close, bool p_resizable, int32_t p_layer);
/* The title in a window's title bar */
extern "C" void OXTEmscriptenSetWindowTitle(uint32_t p_window_id, const unichar_t *p_title, size_t p_length);
/* Whether the user can move, resize and close a window: not while a
 * modal dialog is above it */
extern "C" void OXTEmscriptenSetWindowEnabled(uint32_t p_window_id, bool p_enabled);
/* The sizes that the user can resize a window to */
extern "C" void OXTEmscriptenSetWindowSizeLimits(uint32_t p_window_id, int32_t p_min_width, int32_t p_min_height, int32_t p_max_width, int32_t p_max_height);
/* Where a window is with its frame (its rect when it has none) */
extern "C" void OXTEmscriptenGetWindowFrameRect(uint32_t p_window_id, int32_t *r_left, int32_t *r_top, int32_t *r_right, int32_t *r_bottom);
/* The user clicked the close box of a window's frame */
extern "C" bool OXTEmscriptenHandleWindowClose(uint32_t p_window);
/* OXT-Beyond: a window's opacity (0 to 255), and whether it lets the
 * mouse through to what is under it (em-dc.js) */
extern "C" void OXTEmscriptenSetWindowOpacity(uint32_t p_window_id, uint32_t p_level);
extern "C" void OXTEmscriptenSetWindowIgnoresMouse(uint32_t p_window_id, bool p_ignore);

/* A cursor is a CSS cursor that em-dc.js keeps */
struct OXTCursor
{
	uint32_t id;
};
/* The cursor that the mouse has over a window (0: the browser's own) */
extern "C" void OXTEmscriptenSetWindowCursor(uint32_t p_window, uint32_t p_cursor);

extern "C" uint32_t OXTEmscriptenCreateWindow();
extern "C" void OXTEmscriptenDestroyWindow(uint32_t p_window_id);
extern "C" void OXTEmscriptenRaiseWindow(uint32_t p_window_id);
extern "C" void OXTEmscriptenSetWindowRect(uint32_t p_window_id, uint32_t p_left, uint32_t p_top, uint32_t p_right, uint32_t p_bottom);
extern "C" void OXTEmscriptenGetWindowRect(uint32_t p_window_id, uint32_t *r_left, uint32_t *r_top, uint32_t *r_right, uint32_t *r_bottom);
extern "C" void OXTEmscriptenSetWindowVisible(uint32_t p_window_id, bool p_visible);
extern "C" bool OXTEmscriptenGetWindowVisible(uint32_t p_window_id);

extern "C" void OXTEmscriptenSyncCanvasSize(uint32_t p_window_id, uint32_t p_width, uint32_t p_height);

/* ---------------------------------------------------------------- */

OXTRectangle OXTEmscriptenGetWindowRect(uint32_t p_window_id);
void OXTEmscriptenSetWindowRect(uint32_t p_window_id, const OXTRectangle &p_rect);
/* OXT-Beyond: where the window is with its frame */
OXTRectangle OXTEmscriptenGetWindowFrameRect(uint32_t p_window_id);

/* Whether a stack takes the user's mouse and keys, and whether its window
 * has the keyboard when it opens (em-stack.cpp) */
bool OXTEmscriptenStackTakesEvents(OXTStack *p_stack);
bool OXTEmscriptenStackTakesKeyboard(OXTStack *p_stack);

/* ----------------------------------------------------------------
 * The page's dialogs (em-dialog.js)
 * ---------------------------------------------------------------- */

/* The kinds of dialog (LiveCodeDialog.kAnswer ...) */
enum OXTEmscriptenDialogKind
{
	kOXTEmscriptenDialogKindAnswer,
	kOXTEmscriptenDialogKindAsk,
	kOXTEmscriptenDialogKindPassword,
	kOXTEmscriptenDialogKindColor,
	kOXTEmscriptenDialogKindChoose,
	kOXTEmscriptenDialogKindSave,
};

/* Shows a dialog of the page and waits until one of its buttons is
 * clicked, answering timers and events meanwhile as a modal dialog's
 * loop does on the desktop. r_button is the index of the button
 * clicked (-1 if it was closed otherwise), and r_text (unless nil) the
 * text of the dialog's field.
 *
 * p_type is an answer dialog's icon (0: none, then the
 * kOXTAnswerDialogType* plus one), or for an ask dialog, 1 if p_text is
 * a hint rather than the field's initial text.
 *
 * Returns false, showing nothing, when the engine cannot wait (in a
 * handler that the page called). */
bool OXTEmscriptenShowDialog(OXTEmscriptenDialogKind p_kind,
                            uint32_t p_type,
                            OXTStringRef p_title,
                            OXTStringRef p_message,
                            OXTStringRef *p_buttons,
                            uindex_t p_button_count,
                            OXTStringRef p_text,
                            int32_t &r_button,
                            OXTStringRef *r_text);

/* Lets the user pick files (or a folder) with the browser's file
 * picker, and copies them into the engine's file system, under
 * /uploads. r_paths is their paths, one per line (for a folder, the
 * folder's path), or nil if the user cancelled. p_accept is the
 * picker's filter (the accept attribute of an <input type=file>).
 *
 * Returns false when the engine cannot wait (see above). */
bool OXTEmscriptenPickFiles(OXTStringRef p_title,
                           OXTStringRef p_message,
                           bool p_multiple,
                           bool p_folder,
                           OXTStringRef p_accept,
                           OXTStringRef &r_paths);

/* Gives the user a file of the engine's file system as a download */
bool OXTEmscriptenDownloadFile(OXTStringRef p_path);

/* Opens a file of the engine's file system in a new tab of the browser */
bool OXTEmscriptenShowDocument(OXTStringRef p_path);

/* The folder of the files that the user picked, and the folder whose
 * files are given to the user as downloads when they are written */
#define kOXTEmscriptenUploadsFolder "/uploads"
#define kOXTEmscriptenDownloadsFolder "/downloads"

/* A file or folder of the engine's file system changed: the home folder,
 * which the browser keeps between visits, is written back to the
 * browser's storage soon after (em-system.js) */
extern "C" void OXTEmscriptenStorageChanged(void);

/* ---------------------------------------------------------------- */

class OXTScreenDC: public OXTUIDC
{
public:
	/* ---------- Construction/destruction */
	OXTScreenDC();
	virtual ~OXTScreenDC();
	Boolean open();
	Boolean close(Boolean force);

	/* ---------- Window management */
	uintptr_t dtouint(Drawable d);
	Boolean uinttowindow(uintptr_t, Window &w);
    void* GetNativeWindowHandle(Window p_window);

	/* ---------- Display management */

	virtual bool platform_getdisplays(bool p_effective, OXTDisplayList& x_displays);

	/* ---------- Event loop */
	virtual Boolean wait(real64_t p_duration,
	                     Boolean p_allow_dispatch,
	                     Boolean p_allow_anyevent);

	/* ---------- Extra stuff */

    /* Pops up simple ask/answer dialogues */
    virtual int32_t popupanswerdialog(OXTStringRef *p_buttons, uint32_t p_button_count, uint32_t p_type, OXTStringRef p_title, OXTStringRef p_message, bool p_blocking);
    virtual bool popupaskdialog(uint32_t p_type, OXTStringRef p_title, OXTStringRef p_message, OXTStringRef p_initial, bool p_hint, OXTStringRef& r_result);

    /* The page's dialogs stand in for the system's file and color
     * dialogs, and the browser's print dialog for its print dialogs */
    virtual bool hasfeature(OXTPlatformFeature p_feature);

    /* OXT-Beyond: the browser prints (em-printer.cpp) */
    virtual OXTPrinter *createprinter(void);

    /* OXT-Beyond: an unlocked field has the keyboard focus, or lost it: a
     * touch screen's keyboard comes up for it (em-event.js) */
    virtual void activateIME(Boolean activate);

    /* OXT-Beyond: a snapshot of the page's stacks, as a desktop takes one
     * of its screen; the user drags out the rectangle when it is not given
     * (em-dc.js) */
    virtual OXTImageBitmap *snapshot(OXTRectangle &r, uint4 window, OXTStringRef displayname, OXTPoint *size);

    /* OXT-Beyond: the systemAppearance: the browser's colour scheme on a
     * page that asks for it, and else light, as before (em-dc.js) */
    virtual void getsystemappearance(OXTSystemAppearance &r_appearance);

    /* OXT-Beyond: light while a page is printed (OXTPrinter::DoPrint) */
    virtual bool forcelightappearance(bool p_force);
    virtual bool haswhitearrowsondark(void);

    /* OXT-Beyond: "start using font file" and "stop using font file"
     * (em-font.cpp) */
    virtual bool loadfont(OXTStringRef p_path, bool p_globally, void*& r_loaded_font_handle);
    virtual bool unloadfont(OXTStringRef p_path, bool p_globally, void *r_loaded_font_handle);

    /* Cursors: the canvases' CSS cursors */
    virtual void resetcursors();
    virtual OXTCursorRef createcursor(OXTImageBitmap *image, int2 xhot, int2 yhot);
    virtual void freecursor(OXTCursorRef c);

    // OXT-Beyond: a page cannot ask the browser how large its cursor is, so
    // this says how far a browser's arrow usually reaches below its hot spot
    // (about 20 CSS pixels in Chrome, Firefox and Safari at their usual
    // size), so that a tooltip opens clear of it (tooltip-placement.h).
    virtual int32_t getcursorextentbelowhotspot(void) { return 20; }

    /* The beep: a tone of the beepPitch, beepDuration and beepLoudness */
    virtual void beep();
    virtual void getbeep(uint4 property, int4& r_value);
    virtual void setbeep(uint4 property, int4 beep);

    /* OXT-Beyond: the depth of the screen, which the page's canvas has:
     * 32 bits (RGBA), as on the desktop engines (desktop-dc.cpp) and
     * Android, for the screenDepth and the screenColors. The base
     * class's 0 made a HyperCard stack that checks for colour (HyperGASP's
     * "at least 16 colors") refuse to colour itself in a browser. */
    virtual uint2 getdepth();

    /* The modifier keys and the keys that are down, as the page's
     * latest events say (em-event.js) */
    virtual uint2 querymods();
    virtual bool getkeysdown(OXTListRef& r_list);

    /* Mouse management */
	void update_mouse_press_state(OXTMousePressState p_state, int32_t p_button);
	bool update_mouse_position(const OXTPoint &p_position, OXTStack *p_stack);

	virtual Boolean getmouse(uint2 button, Boolean& r_abort);
    /* OXT-Beyond: the mouseClick, from the event queue */
    virtual Boolean getmouseclick(uint2 button, Boolean& r_abort);
    virtual void platform_querymouse(int16_t& r_x, int16_t& r_y);

    /* OXT-Beyond: drag and drop between the stacks in the page. The drag
     * follows the mouse until its button goes up, and its events are the
     * drag's meanwhile, not the stacks': drag_mouse_position() and
     * drag_mouse_press() return true for those that the drag takes. */
    virtual OXTDragAction dodragdrop(Window w, OXTDragActionSet p_allowed_actions, OXTImage *p_image, const OXTPoint *p_image_offset);
    virtual void queuedmousedown(void);
    virtual void queuedmousemove(bool p_menu_is_open);
    bool drag_mouse_position(void);
    bool drag_mouse_press(OXTMousePressState p_state);

protected:
	void FitWindow();

private:
	Window m_main_window;
	uint32_t m_mouse_button_state;
	OXTPoint m_mouse_position;
	/* The stack of the last position that the stacks got (only compared) */
	OXTStack *m_mouse_stack;

	/* Where a drag is (dodragdrop()) */
	enum OXTEmscriptenDragState
	{
		kOXTEmscriptenDragStateNone,
		/* Following the mouse */
		kOXTEmscriptenDragStateDragging,
		/* Its button went up: the drag drops */
		kOXTEmscriptenDragStateDropped,
		/* It ends with no drop: the browser cancelled the touch that was
		 * the mouse, or the page lost the mouse */
		kOXTEmscriptenDragStateAborted,
		/* Escape cancelled it: it ends with no drop, and has the mouse
		 * until its button goes up */
		kOXTEmscriptenDragStateCancelled,
	};
	OXTEmscriptenDragState m_drag_state;
	/* True once the press that a button made has started a drag (or would
	 * have), so that it starts one at most */
	bool m_drag_click;

	int4 m_beep_pitch;
	int4 m_beep_duration;
	int4 m_beep_loudness;
};

#endif /* ! __OXT_EMSCRIPTEN_DC_H__ */
