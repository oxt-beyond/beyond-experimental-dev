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
#include "debug.h"
#include "util.h"

#include "globals.h"
#include "inputstate.h"
#include "interface-settings.h"

#include "lnxdc.h"
#include "lnx-inputwait.h"

#include "resolution.h"
#include "nomemory.h"

#define XK_Window_L 0xFF6C
#define XK_Window_R 0xFF6D

#include <gdk/gdkkeysyms.h>

#include <locale.h>
#include <time.h>
#include <unistd.h>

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
    if ((OXTField::getactive() == nil && m_im_reset == nullptr) || m_im_is_left)
        return;
    
    OXTAutoStringRef t_text;
    if (!OXTOrTellScript(OXTStringCreateWithBytes((byte_t*)p_utf8_string, strlen(p_utf8_string), kOXTStringEncodingUTF8, false, &t_text)))
        return;
    
    IME_Say(*t_text, false, 0);
}

// OXT-Beyond: How long what comes next waits for what an input method that is another program says
// to a key (it can have nothing to say), and for more of it once it has said something, in seconds
static const double kOXTLinuxInputMethodAnswers = 0.1;
static const double kOXTLinuxInputMethodGoesOn = 0.01;

// How many of the keys that it has are remembered
static const size_t kOXTLinuxInputMethodKeys = 256;

static double OXTLinuxSteadySeconds(void)
{
    struct timespec t_time;
    clock_gettime(CLOCK_MONOTONIC, &t_time);
    return t_time.tv_sec + t_time.tv_nsec / 1e9;
}

// What the input method says: at once, or among the events that wait for their turn
void OXTScreenDC::IME_Say(OXTStringRef p_text, bool p_composing, int32_t p_caret)
{
    m_im_has_said = true;
    if (!m_im_is_asked)
    {
        // (It can have more to say to that key, which comes at once then)
        if (m_im_awaited_until != 0.0)
            m_im_awaited_until = OXTLinuxSteadySeconds() + kOXTLinuxInputMethodGoesOn;
        EnqueueInputText(p_text, p_composing, p_caret);
        return;
    }
    
    if (m_im_reset != nullptr)
    {
        if (p_composing)
            m_im_reset->ends = OXTStringIsEmpty(p_text);
        else
            m_im_reset->text.Reset(p_text);
        return;
    }
    
    // (What it says while a handler runs because of this waits)
    OXTLinuxInputMethodWait t_handler(false);
    m_im_is_asked = false;
    if (p_composing)
        IME_Compose(p_text, p_caret);
    else
        IME_Insert(p_text);
    m_im_is_asked = true;
}

// Whether the field shows what is composed. (There is one active field at most)
static bool OXTLinuxFieldIsComposing(void)
{
    OXTField *t_field = OXTField::getactive();
    findex_t t_start, t_finish;
    return t_field != nil && t_field->getcompositionrange(t_start, t_finish);
}

// Whether a field shows that text, as what is composed or what was when the user went elsewhere
bool OXTScreenDC::IME_Shows(OXTStringRef p_text)
{
    return *m_im_shown != nil && OXTStringIsEqualTo(*m_im_shown, p_text, kOXTStringOptionCompareExact);
}

void OXTScreenDC::IME_Insert(OXTStringRef p_text)
{
    OXTField *t_field = OXTField::getactive();
    if (t_field == nil)
        return;
    
    // OXT-Beyond: When the user clicks elsewhere, the field keeps what was composed. Input methods
    // give that as a text too then (IBus does when a field loses the keyboard, one of X11 when it
    // is reset): it was there twice.
    if (!OXTLinuxFieldIsComposing() && IME_Shows(p_text))
        return;
    m_im_shown.Reset();
    
    // OXT-Beyond: What was shown while it was composed is not part of the text. Some
    // input methods take it back only after this (IBus, that of GNOME: the accent of a dead
    // key stayed before the letter that it was typed for), and a key leaves it where it is.
    t_field->stopcomposition(True, False);
    t_field = OXTField::getactive();
    if (t_field == nil)
        return;
    
    // OXT-Beyond: What is composed from now on goes after this text, and is shown when that is
    // in the field. A handler of keyDown that waits for messages, say, had it shown before the
    // text, where it stayed.
    OXTField *t_outer_field = m_im_field;
    m_im_field = t_field;
    
    // One character comes as a key does. (OXT-Beyond: also one that is two of UTF-16.)
    codepoint_t t_first = OXTStringGetCodepointAtIndex(p_text, 0);
    if (OXTStringGetLength(p_text) == (t_first < 0x10000 ? 1u : 2u))
    {
        if (OXTStringIsNative(p_text))
            OXTdispatcher->wkdown(t_field->getstack()->getwindow(), p_text, t_first);
        else
            OXTdispatcher->wkdown(t_field->getstack()->getwindow(), p_text, t_first|XK_Class_codepoint);
    }
    else
    {
        // Insert the text from the IME into the active field
        t_field->finsertnew(FT_IMEINSERT, p_text, LCH_UNICODE);
    }
    
    m_im_field = t_outer_field;
    std::unique_ptr<OXTLinuxInputText> t_next = std::move(m_im_composes_next);
    if (t_next != nullptr)
        IME_Compose(*t_next->text, t_next->caret);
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
    bool t_success;
    t_success = OXTStringCreateWithBytes((byte_t*)t_utf8_string, strlen(t_utf8_string), kOXTStringEncodingUTF8, false, &t_string);
    g_free(t_utf8_string);
    if (!OXTOrTellScript(t_success))
        return;
    
    IME_Say(*t_string, true, t_cursor_pos);
}

// Whether the input method composes nothing (any more)
static bool OXTLinuxInputMethodIsIdle(GtkIMContext *p_context)
{
    gchar *t_utf8_string;
    gint t_caret;
    gtk_im_context_get_preedit_string(p_context, &t_utf8_string, NULL, &t_caret);
    bool t_idle = *t_utf8_string == '\0';
    g_free(t_utf8_string);
    return t_idle;
}

void OXTScreenDC::IME_Compose(OXTStringRef p_text, int32_t p_caret)
{
    OXTField *t_field = OXTField::getactive();
    if (t_field == nil)
        return;
    
    if (t_field == m_im_field)
    {
        m_im_composes_next.reset(new OXTLinuxInputText(p_text, true, p_caret));
        return;
    }
    
    // (What has waited for its turn can be over: the input method was told that another field
    // has the keyboard, say)
    if (OXTStringIsEmpty(p_text) || OXTLinuxInputMethodIsIdle(m_im_context))
    {
        if (OXTLinuxFieldIsComposing())
            m_im_shown.Reset();
        t_field->stopcomposition(True, False);
        // (It can compose something that it does not show. The field has it begin anew when the
        // user goes elsewhere)
        if (m_im_composes)
            t_field->startcomposition();
        return;
    }
    
    // Do the insert
    m_im_shown.Reset(p_text);
    t_field->startcomposition();
    t_field->finsertnew(FT_IMEINSERT, p_text, LCH_UNICODE);
    
    // Update the cursor position, unless a handler of the messages about the text has
    // deleted the field
    t_field = OXTField::getactive();
    if (t_field != nil)
        t_field->setcompositioncursoroffset(p_caret);
}

void OXTScreenDC::IME_OnPreeditEnd(GtkIMContext*)
{
    m_im_composes = false;
    IME_Say(kOXTEmptyString, true, 0);
}

void OXTScreenDC::IME_OnPreeditStart(GtkIMContext*)
{
    // (IME_OnPreeditChanged says what is composed, if it is shown)
    m_im_composes = true;
    IME_Say(kOXTEmptyString, true, 0);
}

void OXTScreenDC::IME_OnRetrieveSurrounding(GtkIMContext*)
{
    ;
}

// OXT-Beyond: The field that has the keyboard, or nil. (A field that has a selection stays the
// active one when it loses the keyboard: what was typed in another window then went to its card)
OXTField *OXTScreenDC::IME_GetField(void)
{
    OXTField *t_field = OXTField::getactive();
    return t_field != nil && t_field->getstate(CS_KFOCUSED) ? t_field : nil;
}

// Whether the input method takes the key. What it makes of it comes to IME_OnCommit and
// IME_OnPreeditChanged, now or later.
bool OXTScreenDC::IME_FilterKey(GdkEventKey& p_event, bool p_given_back)
{
    if (m_im_context == nil)
        return false;
    
    // (The field that has it begin anew, which waits for this, need not be the active one then)
    OXTLinuxInputMethodWait t_wait(m_im_is_of_x11);
    if (m_im_reset != nullptr)
        return gtk_im_context_filter_keypress(m_im_context, &p_event) || p_event.hardware_keycode == 0;
    
    OXTField *t_field = IME_GetField();
    if (t_field == nil)
    {
        if (p_given_back && m_im_window != nil)
            IME_TakeBack(p_event);
        return p_given_back && p_event.hardware_keycode == 0;
    }
    
    // OXT-Beyond: (the window can have been made anew since the field got the keyboard)
    Window t_window = t_field->getstack()->getwindow();
    if (t_window == nil)
        return false;
    if (t_window != m_im_window)
    {
        IME_SetWindow(t_window);
        gtk_im_context_focus_in(m_im_context);
    }
    
    // OXT-Beyond: A text that comes after a key is another one than what a field has kept. (A
    // press of no key is a text itself, from an input method of X11)
    if (p_event.type == GDK_KEY_PRESS && p_event.hardware_keycode != 0 && !OXTLinuxFieldIsComposing())
        m_im_shown.Reset();
    if (!p_given_back)
        IME_TellPlace();
    GdkEventKey *t_outer_key = m_im_key;
    m_im_key = &p_event;
    bool t_gives_back = p_given_back || m_im_gave_key;
    bool t_taken = gtk_im_context_filter_keypress(m_im_context, &p_event);
    m_im_key = t_outer_key;
    if (t_taken && !t_gives_back && m_im_answers_later && !m_im_has_said)
    {
        // (Those that it makes a text of do not come back, so the oldest ones are forgotten)
        if (m_im_has_keys.size() == kOXTLinuxInputMethodKeys)
            m_im_has_keys.erase(m_im_has_keys.begin());
        m_im_has_keys.push_back({p_event.type, p_event.time, p_event.hardware_keycode});
        m_im_awaited_until = OXTLinuxSteadySeconds() + kOXTLinuxInputMethodAnswers;
    }
    return t_taken || (p_given_back && p_event.hardware_keycode == 0);
}

// OXT-Beyond: Whether the event is something that the input method gives back: a key that it had,
// or, if it is one of X11 itself, a text, which is a press of no key
bool OXTScreenDC::IME_GivesBack(const GdkEvent *p_event)
{
    if (p_event->type != GDK_KEY_PRESS && p_event->type != GDK_KEY_RELEASE)
        return false;
    
    // (GTK's dialogs have one of their own)
    if (m_im_is_of_x11 && p_event->key.hardware_keycode == 0)
        return p_event->key.window == backdrop || OXTdispatcher->findstackd(p_event->key.window) != NULL;
    for (size_t i = 0; i < m_im_has_keys.size(); i++)
    {
        const OXTLinuxGivenKey& t_key = m_im_has_keys[i];
        if (t_key.type == p_event->type && t_key.time == p_event->key.time && t_key.keycode == p_event->key.hardware_keycode)
        {
            // (It is done with those before this one too)
            m_im_has_keys.erase(m_im_has_keys.begin(), m_im_has_keys.begin() + i + 1);
            if (m_im_has_keys.empty())
                m_im_awaited_until = 0.0;
            return true;
        }
    }
    
    // (IBus and Fcitx can also give keys of their own. This bit says so, which X11 does not have)
    return m_im_answers_later && !m_im_is_of_x11 && (p_event->key.state & (1 << 25)) != 0;
}

// OXT-Beyond: An input method can be another program (IBus, Fcitx). It is given a key when that has
// its turn, and says later what it makes of it, or gives it back. What comes next waits for that: when
// a script had taken its time, a click that came after some letters was dealt with before them, and
// they went into the field that was clicked. (Not for long. It may have nothing to say, or not run well.)
void OXTScreenDC::IME_AwaitAnswer(void)
{
    while (m_im_awaited_until != 0.0 && (pendingevents == NULL || !pendingevents->is_answer))
    {
        if (OXTLinuxSteadySeconds() >= m_im_awaited_until)
        {
            m_im_awaited_until = 0.0;
            break;
        }
        usleep(500);
        EnqueueGdkEvents();
    }
}

// OXT-Beyond: Tells an input method of X11 itself that what it has given back is there, when no
// field has the keyboard any more. Until then it keeps all that is typed later, which came in the
// next field that was clicked. It is only heard of by the one that has the focus.
void OXTScreenDC::IME_TakeBack(GdkEventKey& p_event)
{
    m_im_is_left = true;
    gtk_im_context_focus_in(m_im_context);
    gtk_im_context_filter_keypress(m_im_context, &p_event);
    gtk_im_context_focus_out(m_im_context);
    m_im_is_left = false;
}

void OXTScreenDC::clearIME(Window w)
{
    if (!m_has_gtk)
        return;
    
    // OXT-Beyond: (A field does that while something is composed, before it takes what it shows of
    // it for its own. What the input method says to this is for that field)
    OXTLinuxInputReset t_reset;
    {
        OXTLinuxInputMethodIsAsked t_asked(m_im_is_asked, m_im_has_said);
        OXTLinuxInputMethodWait t_wait(m_im_is_of_x11);
        m_im_reset = &t_reset;
        gtk_im_context_reset(m_im_context);
        
        // One of X11 gives the text a little later than it says that it composes nothing any more.
        // That has to come while the field has the keyboard: when that goes, libX11 1.8.13 and later
        // forget what was given back, and each text that was typed after it came one too late
        double t_until = OXTLinuxSteadySeconds() + kOXTLinuxInputMethodAnswers;
        while (m_im_is_of_x11 && *t_reset.text == nil && OXTLinuxSteadySeconds() < t_until)
        {
            usleep(500);
            EnqueueGdkEvents();
        }
        m_im_reset = nullptr;
    }
    
    // (When such a one has no text to give, the field keeps what it shows)
    if (m_im_is_of_x11 && *t_reset.text == nil)
        return;
    
    OXTField *t_field = OXTField::getactive();
    if (*t_reset.text != nil)
    {
        // (When it is what is shown, that stays where it is. It does not go to the place that
        // was clicked)
        if (t_field == nil)
            EnqueueInputText(*t_reset.text, false, 0);
        else if (IME_Shows(*t_reset.text))
            t_field->stopcomposition(False, False);
        else
            IME_Insert(*t_reset.text);
    }
    else if (t_reset.ends)
        IME_Compose(kOXTEmptyString, 0);
    else if (m_im_answers_later)
        m_im_awaited_until = OXTLinuxSteadySeconds() + kOXTLinuxInputMethodAnswers;
}

OXTLinuxUserCharacters::OXTLinuxUserCharacters(void)
    : m_own(setlocale(LC_CTYPE, NULL))
{
    setlocale(LC_CTYPE, "");
}

OXTLinuxUserCharacters::~OXTLinuxUserCharacters(void)
{
    setlocale(LC_CTYPE, m_own.c_str());
}

// OXT-Beyond: The window that the input method works for. One of X11 begins anew with each that
// it is told, also with the same one: when Tab went to the next field, it lost what was typed
// next, and now and then the engine waited for it for ever.
void OXTScreenDC::IME_SetWindow(Window p_window)
{
    if (p_window == m_im_window)
        return;
    OXTLinuxUserCharacters t_characters;
    OXTLinuxInputMethodWait t_wait(m_im_is_of_x11);
    gtk_im_context_set_client_window(m_im_context, p_window);
    m_im_window = p_window;
    m_im_place = kOXTEmptyRectangle;
    
    // (What one of X11 gives back for a window that is gone does not come. It is told that it is
    // there with a press of no key)
    if (p_window != nil && m_im_is_of_x11 && !m_im_has_keys.empty())
    {
        m_im_has_keys.clear();
        GdkEvent *t_event = gdk_event_new(GDK_KEY_PRESS);
        t_event->key.window = (Window)g_object_ref(p_window);
        IME_TakeBack(t_event->key);
        gdk_event_free(t_event);
    }
}

void OXTScreenDC::IME_LeaveWindow(Window p_window)
{
    if (m_im_context != nil && p_window == m_im_window)
        IME_SetWindow(nil);
}

// OXT-Beyond: Whether GTK brings the input method along, which answers at once then. All others are
// taken for other programs (IBus, Fcitx)
static bool OXTLinuxInputMethodIsOfGtk(const char *p_name)
{
    static const char *const s_names[] =
    {
        "gtk-im-context-simple", "gtk-im-context-none", "am_et", "cedilla", "cyrillic_translit",
        "inuktitut", "ipa", "multipress", "thai", "ti_er", "ti_et", "viqr",
    };
    for (const char *t_name : s_names)
        if (strcmp(t_name, p_name) == 0)
            return true;
    return false;
}

void OXTScreenDC::activateIME(Boolean activate)
{
    if (!m_has_gtk)
        return;
    
    // SN-2015-04-22: [[ Bug 14994 ]] Ensure that there is an activeField
    //  before starting the IME in it.
    OXTField *t_field = OXTField::getactive();
    OXTLinuxInputMethodWait t_wait(m_im_is_of_x11);
    if (activate && t_field != nil)
    {
        // OXT-Beyond: (GTK chooses the input method and opens it in here)
        OXTLinuxUserCharacters t_characters;
        IME_SetWindow(t_field->getstack()->getwindow());
        gtk_im_context_focus_in(m_im_context);
        
#ifdef _LINUX_GTK3
        const char *t_name = gtk_im_multicontext_get_context_id((GtkIMMulticontext *)m_im_context);
#else
        const char *t_name = ((GtkIMMulticontext *)m_im_context)->context_id;
#endif
        m_im_is_of_x11 = t_name != NULL && strcmp(t_name, "xim") == 0;
        m_im_answers_later = t_name != NULL && !OXTLinuxInputMethodIsOfGtk(t_name);
        
        if (OXTInterfaceControlSettings() . allow_inline_input)
            gtk_im_context_set_use_preedit(m_im_context, TRUE);
        else
            gtk_im_context_set_use_preedit(m_im_context, FALSE);
    }
    else
    {
        // (What it gives up now was composed in the field that loses the keyboard)
        OXTLinuxInputMethodIsAsked t_asked(m_im_is_asked, m_im_has_said, !m_im_is_of_x11);
        m_im_composes = false;
        gtk_im_context_focus_out(m_im_context);
    }
}

// OXT-Beyond: Whether the input method may have more to say to the last key. The engine does not
// sleep for longer than that then
bool OXTScreenDC::IME_IsAwaited(real8& x_sleep)
{
    double t_time = OXTLinuxSteadySeconds();
    if (t_time < m_im_awaited_until)
    {
        x_sleep = OXTMin(x_sleep, m_im_awaited_until - t_time);
        return true;
    }
    m_im_awaited_until = 0.0;
    return false;
}

// OXT-Beyond: Tells the input method where one writes. What it can make of the letters is listed
// there, and it shows there what it composes, if the field doesn't. (Both were in the corner of the
// window, over the text.) This is done before it is given a key, and when there is nothing else to
// do, as GTK's own fields do it: what it composes moves that place.
void OXTScreenDC::IME_TellPlace(void)
{
    OXTField *t_field = IME_GetField();
    if (!m_im_answers_later || t_field == nil)
        return;
    
    OXTStack *t_stack = t_field->getstack();
    OXTRectangle t_caret;
    if (t_stack->getwindow() != m_im_window || !t_field->getcaretrect(t_caret))
        return;
    
    // (It looks where the window is when it is told this)
    OXTPoint t_top = OXTPointMake(t_caret.x, t_caret.y);
    OXTPoint t_bottom = OXTPointMake(t_caret.x, t_caret.y + t_caret.height);
    OXTPoint t_on_screen = t_stack->stacktogloballoc(t_top);
    t_top = logicaltoscreenpoint(t_stack->stacktowindowloc(t_top));
    t_bottom = logicaltoscreenpoint(t_stack->stacktowindowloc(t_bottom));
    OXTRectangle t_place = OXTRectangleMake(t_on_screen.x, t_on_screen.y, 1, t_bottom.y - t_top.y);
    if (OXTU_equal_rect(t_place, m_im_place))
        return;
    m_im_place = t_place;
    
    GdkRectangle t_cursor = { t_top.x, t_top.y, t_place.width, t_place.height };
    OXTLinuxInputMethodWait t_wait(m_im_is_of_x11);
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
    OXTLinuxForgetTrappedErrors();
}
