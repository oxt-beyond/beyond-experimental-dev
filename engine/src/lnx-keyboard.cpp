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

// The keyboard: which key it is, which ones are down, and the input method, which
// makes characters of more than one key

#include "lnxprefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "dispatch.h"
#include "stack.h"
#include "field.h"
#include "util.h"

#include "globals.h"
#include "inputstate.h"
#include "interface-settings.h"

#include "lnxdc.h"

#include "resolution.h"

#define XK_Window_L 0xFF6C
#define XK_Window_R 0xFF6D

#include <gdk/gdkkeysyms.h>

KeySym OXTScreenDC::translatekeysym(KeySym sym, uint4 keycode)
{
	// Major assumption: GDK keysyms are the same as X11 keysyms
    switch (sym)
	{
	case 0:
		switch (keycode)
		{
		case 115:
			return XK_Window_L;
		case 116:
			return XK_Window_R;
		case 117:

			return XK_Menu;
		}
		break;
	case XK_L4:
	case XK_Undo:
		return XK_osfUndo;
	case XK_L10:
	case XK_apCut:
	case XK_SunCut:
		return XK_osfCut;
	case XK_L6:
	case XK_apCopy:
	case XK_SunCopy:
		return XK_osfCopy;
	case XK_L8:
	case XK_apPaste:
	case XK_SunPaste:
		return XK_osfPaste;
	case XK_Help:
		return XK_osfHelp;
	case XK_osfInsert:
	case XK_hpInsertChar:
		return XK_Insert;
	case XK_osfDelete:
	case XK_hpDeleteChar:
		return XK_Delete;
	case XK_ISO_Left_Tab: /* X11 shift-tab keysym */
	case 0x1000FF74: // HP shift-tab keysysm
		return XK_Tab;
	}
	return sym;
}

static Boolean isKeyPressed(char *km, uint1 keycode)
{
	return (km[keycode >> 3] >> (keycode & 7)) & 1;
}

bool OXTScreenDC::getkeysdown(OXTListRef& r_list)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable(',', &t_list))
		return false;

    // GDK keymap for mapping hardware keycodes to symbols
    GdkKeymap *t_keymap;
    t_keymap = gdk_keymap_get_for_display(dpy);
    
    // GDK does not provide a wrapper for XQueryKeymap so we have to use it
    // directly if we want to get the key state from X11.
	char km[32];
	OXTInputSetModifiers(querymods());
    x11::XQueryKeymap(x11::gdk_x11_display_get_xdisplay(dpy), km);
    
    // Translate the engine modifiers to GDK modifiers
    gint t_mods = 0;
    if (OXTInputGetModifiers() & (MS_SHIFT|MS_CAPS_LOCK))
        t_mods |= GDK_SHIFT_MASK;
    if (OXTInputGetModifiers() & MS_CONTROL)
        t_mods |= GDK_CONTROL_MASK;
    if (OXTInputGetModifiers() & MS_MOD1)
        t_mods |= GDK_MOD1_MASK;
    if (OXTInputGetModifiers() & MS_MOD2)
        t_mods |= GDK_MOD2_MASK;
    if (OXTInputGetModifiers() & MS_MOD3)
        t_mods |= GDK_MOD3_MASK;
    if (OXTInputGetModifiers() & MS_MOD4)
        t_mods |= GDK_MOD4_MASK;
    if (OXTInputGetModifiers() & MS_MOD5)
        t_mods |= GDK_MOD5_MASK;
    
    // Loop through the list of hardware keys
	for (int i = 0; i < 256; i++)
	{
		if (!isKeyPressed(km, i))
			continue;
		
		// OXT-Beyond: a key that means nothing on this keyboard is left out. (With one
		// of them down, the keysDown was an error for the script.)
		guint t_keyval = 0;
		if (!gdk_keymap_translate_keyboard_state(t_keymap, i, GdkModifierType(t_mods), 0, &t_keyval, NULL, NULL, NULL) ||
			t_keyval == 0)
			continue;
		
		if (!OXTListAppendInteger(*t_list, t_keyval))
			return false;
	}

	return OXTListCopy(*t_list, r_list);
}

void OXTScreenDC::setmods(guint state, KeySym sym,
                         uint2 button, Boolean release)
{
	if (lockmods)
		return;

    // Set the button state
    uint2 t_buttons = 0;
    if (state & GDK_BUTTON1_MASK)
        t_buttons |= 1;
    if (state & GDK_BUTTON2_MASK)
        t_buttons |= 2;
    if (state & GDK_BUTTON3_MASK)
        t_buttons |= 4;
    if (state & GDK_BUTTON4_MASK)
        t_buttons |= 8;
    if (state & GDK_BUTTON5_MASK)
        t_buttons |= 16;
    
	if (button)
    {
        // Update the particular button
        if (release)
			OXTInputSetButtons(t_buttons & ~(1 << (button-1)));
		else
			OXTInputSetButtons(t_buttons |  (1 << (button-1)));
    }
	else
    {
		// Update all the buttons
        OXTInputSetButtons(t_buttons);
    }
    
    // Assumption: GDK keysyms and X11 keysyms have the same values
	if (sym >= XK_Shift_L && sym <= XK_Hyper_R)
		OXTInputSetModifiers(querymods());
	else
	{
		// Convert the GDK modifier flags
        OXTInputSetModifiers(0);
        if (state & GDK_SHIFT_MASK)
            OXTInputSetModifiers(OXTInputGetModifiers() | MS_SHIFT);
        if (state & GDK_LOCK_MASK)
            OXTInputSetModifiers(OXTInputGetModifiers() | MS_CAPS_LOCK);
        if (state & GDK_CONTROL_MASK)
            OXTInputSetModifiers(OXTInputGetModifiers() | MS_CONTROL);
        if (state & GDK_MOD1_MASK)
            OXTInputSetModifiers(OXTInputGetModifiers() | MS_MOD1);
        if (state & GDK_MOD2_MASK)
            OXTInputSetModifiers(OXTInputGetModifiers() | MS_MOD2);
        if (state & GDK_MOD3_MASK)
            OXTInputSetModifiers(OXTInputGetModifiers() | MS_MOD3);
        if (state & GDK_MOD4_MASK)
            OXTInputSetModifiers(OXTInputGetModifiers() | MS_MOD4);
        if (state & GDK_MOD5_MASK)
            OXTInputSetModifiers(OXTInputGetModifiers() | MS_MOD5);
	}
}

uint2 OXTScreenDC::querymods()
{
	if (lockmods)
		return OXTInputGetModifiers();
    
    GdkModifierType state;
    gdk_display_get_pointer(dpy, NULL, NULL, NULL, &state);

	// MW-2010-10-13: [[ Bug 9059 ]] Map the X masks to our masks correctly - previously
	//   this ditched the capsLock mask.
	unsigned int t_rstate;
	t_rstate = 0;
	if ((state & GDK_SHIFT_MASK) != 0)
		t_rstate |= MS_SHIFT;
	if ((state & GDK_LOCK_MASK) != 0)
		t_rstate |= MS_CAPS_LOCK;
	if ((state & GDK_CONTROL_MASK) != 0)
		t_rstate |= MS_CONTROL;
	if ((state & GDK_MOD1_MASK) != 0)
		t_rstate |= MS_MOD1;
	if ((state & GDK_MOD2_MASK) != 0)
		t_rstate |= MS_MOD2;

	return t_rstate;
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::IME_OnCommit(GtkIMContext*, gchar *p_utf8_string)
{
    // OXT-Beyond: an input method can answer when the field no longer has the focus
    OXTField *t_field = OXTField::getactive();
    if (t_field == nil)
        return;
    
    OXTAutoStringRef t_text;
    /* UNCHECKED */ OXTStringCreateWithBytes((byte_t*)p_utf8_string, strlen(p_utf8_string), kOXTStringEncodingUTF8, false, &t_text);
    
    // OXT-Beyond: What was shown while it was composed is not part of the text. Some
    // input methods take it back only after this (IBus, that of GNOME: the accent of a dead
    // key stayed before the letter that it was typed for), and a key leaves it where it is.
    t_field->stopcomposition(True, False);
    t_field = OXTField::getactive();
    if (t_field == nil)
        return;
    
    // One character comes as a key does. (OXT-Beyond: also one that is two of UTF-16.)
    codepoint_t t_first = OXTStringGetCodepointAtIndex(*t_text, 0);
    if (OXTStringGetLength(*t_text) == (t_first < 0x10000 ? 1u : 2u))
    {
        if (OXTStringIsNative(*t_text))
            OXTdispatcher->wkdown(t_field->getstack()->getwindow(), *t_text, t_first);
        else
            OXTdispatcher->wkdown(t_field->getstack()->getwindow(), *t_text, t_first|XK_Class_codepoint);
    }
    else
    {
        // Insert the text from the IME into the active field
        t_field->finsertnew(FT_IMEINSERT, *t_text, LCH_UNICODE);
    }
}

bool OXTScreenDC::IME_OnDeleteSurrounding(GtkIMContext*, gint p_offset, gint p_length)
{
    return false;
}

void OXTScreenDC::IME_OnPreeditChanged(GtkIMContext* p_context)
{
    OXTField *t_field = OXTField::getactive();
    if (t_field == nil)
        return;
    
    // Get the string. We ignore the attributes list entirely.
    gchar *t_utf8_string;
    gint t_cursor_pos;
    gtk_im_context_get_preedit_string(p_context, &t_utf8_string, NULL, &t_cursor_pos);
    
    OXTAutoStringRef t_string;
    /* UNCHECKED */ OXTStringCreateWithBytes((byte_t*)t_utf8_string, strlen(t_utf8_string), kOXTStringEncodingUTF8, false, &t_string);
    g_free(t_utf8_string);
    
    // Do the insert
    t_field->startcomposition();
    t_field->finsertnew(FT_IMEINSERT, *t_string, LCH_UNICODE);
    
    // Update the cursor position, unless a handler of the messages about the text has
    // deleted the field
    t_field = OXTField::getactive();
    if (t_field != nil)
        t_field->setcompositioncursoroffset(t_cursor_pos);
}

void OXTScreenDC::IME_OnPreeditEnd(GtkIMContext*)
{
    OXTField *t_field = OXTField::getactive();
    if (t_field == nil)
        return;
    
    t_field->stopcomposition(True, False);
}

void OXTScreenDC::IME_OnPreeditStart(GtkIMContext*)
{
    OXTField *t_field = OXTField::getactive();
    if (t_field == nil)
        return;
    
    t_field->startcomposition();
}

void OXTScreenDC::IME_OnRetrieveSurrounding(GtkIMContext*)
{
    ;
}

void OXTScreenDC::clearIME(Window w)
{
    if (!m_has_gtk)
        return;
    
    gtk_im_context_reset(m_im_context);
}

void OXTScreenDC::activateIME(Boolean activate)
{
    if (!m_has_gtk)
        return;
    
    // SN-2015-04-22: [[ Bug 14994 ]] Ensure that there is an activeField
    //  before starting the IME in it.
    OXTField *t_field = OXTField::getactive();
    if (activate && t_field != nil)
    {
        m_im_window = t_field->getstack()->getwindow();
        gtk_im_context_set_client_window(m_im_context, m_im_window);
        gtk_im_context_focus_in(m_im_context);
        
        if (OXTInterfaceControlSettings() . allow_inline_input)
            gtk_im_context_set_use_preedit(m_im_context, TRUE);
        else
            gtk_im_context_set_use_preedit(m_im_context, FALSE);
    }
    else
    {
        gtk_im_context_focus_out(m_im_context);
    }
}

// GTK only keeps the address of the window that is typed in
void OXTScreenDC::LetGoOfIMEWindow(GdkWindow *p_window)
{
    if (m_im_window != p_window)
        return;
    
    gtk_im_context_set_client_window(m_im_context, NULL);
    m_im_window = nullptr;
}

void OXTScreenDC::configureIME(int32_t x, int32_t y)
{
    if (!m_has_gtk)
        return;
    
    // OXT-Beyond: [[ HiDPI ]] The caret is given in logical coords
    OXTPoint t_loc;
    t_loc = logicaltoscreenpoint(OXTPointMake(x, y));
    
    GdkRectangle t_cursor;
    t_cursor.x = t_loc.x;
    t_cursor.y = t_loc.y;
    t_cursor.width = t_cursor.height = 1;
    
    gtk_im_context_set_cursor_location(m_im_context, &t_cursor);
}

void OXTLinuxTakeKeyboardFrom(GdkWindow *p_layer, GdkWindow *p_window)
{
    x11::Display *t_display = x11::gdk_x11_display_get_xdisplay(OXTLinuxGetDisplay());
    x11::Window t_layer = x11::gdk_x11_drawable_get_xid(p_layer);
    x11::Window t_window;
    int t_revert;
    
    // From the window that has the focus out to the layer's, or to none (the focus can be nowhere,
    // or follow the pointer: 0 and 1 are no windows). One of them can go while this runs
    gdk_error_trap_push();
    x11::XGetInputFocus(t_display, &t_window, &t_revert);
    while (t_window > 1 && t_window != t_layer)
    {
        x11::Window t_root, t_parent;
        x11::Window *t_children = NULL;
        unsigned int t_child_count = 0;
        if (!x11::XQueryTree(t_display, t_window, &t_root, &t_parent, &t_children, &t_child_count))
            break;
        if (t_children != NULL)
            x11::XFree(t_children);
        t_window = t_parent;
    }
    if (t_window == t_layer)
        x11::XSetInputFocus(t_display, x11::gdk_x11_drawable_get_xid(p_window), RevertToParent, CurrentTime);
    gdk_flush();
    gdk_error_trap_pop();
}
