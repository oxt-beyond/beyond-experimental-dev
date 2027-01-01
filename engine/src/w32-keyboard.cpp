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

// The keyboard: which key it is, which ones are down, the messages of Windows about it,
// and the input method, which makes characters of more than one key

#include "prefix.h"
#include "w32dsk-legacy.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "dispatch.h"
#include "stack.h"
#include "field.h"
#include "util.h"
#include "debug.h"
#include "osspec.h"

#include "globals.h"
#include "inputstate.h"
#include "engine-settings.h"
#include "interface-settings.h"

#include "w32dc.h"
#include "nomemory.h"

#define VK_LAST 0xDE   //last is 222

static uint2 keysyms[] =
    {
        /* 0x00 */ 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
		/* 0x08 */ 0xFF08, 0xFF09, 0x0000, 0x0000, 0xFFBD, 0xFF0D, 0x0000, 0x0000,
		/* 0x10 */ 0xFFE1, 0xFFE3, 0xFFE9, 0xFF13, 0xFFE5, 0x0000, 0x0000, 0x0000,
		/* 0x18 */ 0x0000, 0x0000, 0x0000, 0xFF1B, 0x0000, 0x0000, 0x0000, 0x0000,
		/* 0x20 */ 0x0020, 0xFF55, 0xFF56, 0xFF57, 0xFF50, 0xFF51, 0xFF52, 0xFF53,
		/* 0x28 */ 0xFF54, 0xFF60, 0xFF61, 0xFF62, 0xFF61, 0xFF63, 0xFFFF, 0xFF6A,
		/* 0x30 */ 0x0030, 0x0031, 0x0032, 0x0033, 0x0034, 0x0035, 0x0036, 0x0037,
		/* 0x38 */ 0x0038, 0x0039, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
		/* 0x40 */ 0x0000, 0x0061, 0x0062, 0x0063, 0x0064, 0x0065, 0x0066, 0x0067,
		/* 0x48 */ 0x0068, 0x0069, 0x006A, 0x006B, 0x006C, 0x006D, 0x006E, 0x006F,
		/* 0x50 */ 0x0070, 0x0071, 0x0072, 0x0073, 0x0074, 0x0075, 0x0076, 0x0077,
		/* 0x58 */ 0x0078, 0x0079, 0x007A, 0xFF6C, 0xFF6D, 0xFF67, 0x0000, 0x0000,
		/* 0x60 */ 0xFFB0, 0xFFB1, 0xFFB2, 0xFFB3, 0xFFB4, 0xFFB5, 0xFFB6, 0xFFB7,
		/* 0x68 */ 0xFFB8, 0xFFB9, 0xFFAA, 0xFFAB, 0xFFAC, 0xFFAD, 0xFFAE, 0xFFAF,
		/* 0x70 */ 0xFFBE, 0xFFBF, 0xFFC0, 0xFFC1, 0xFFC2, 0xFFC3, 0xFFC4, 0xFFC5,
		/* 0x78 */ 0xFFC6, 0xFFC7, 0xFFC8, 0xFFC9, 0xFFCA, 0xFFCB, 0xFFCC, 0xFFCD,
		/* 0x80 */ 0xFFCE, 0xFFCF, 0xFFD0, 0xFFD1, 0xFFD2, 0xFFD3, 0xFFD4, 0xFFD5,
		/* 0x88 */ 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
		/* 0x90 */ 0xFF7F, 0xFF14, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
		/* 0x98 */ 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
		/* 0xA0 */ 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
		/* 0xA8 */ 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
		/* 0xB0 */ 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
		/* 0xB8 */ 0x0000, 0x0000, 0x003B, 0x003D, 0x002C, 0x002D, 0x002E, 0x002F,
		/* 0xC0 */ 0x0060, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
		/* 0xC8 */ 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 
		/* 0xD0 */ 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
		/* 0xD8 */ 0x0000, 0x0000, 0x0000, 0x005B, 0x005C, 0x005D, 0x0027
    };

static uint2 shift_keysyms[] =
    {
        /* 0x00 */ 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
		/* 0x08 */ 0xFF08, 0xFF09, 0x0000, 0x0000, 0xFFB5, 0xFF0D, 0x0000, 0x0000,
		/* 0x10 */ 0xFFE1, 0xFFE3, 0xFFE9, 0xFF6b, 0xFFE5, 0x0000, 0x0000, 0x0000,
		/* 0x18 */ 0x0000, 0x0000, 0x0000, 0xFF1B, 0x0000, 0x0000, 0x0000, 0x0000,
		/* 0x20 */ 0x0020, 0xFF55, 0xFF56, 0xFF57, 0xFF50, 0xFF51, 0xFF52, 0xFF53,
		/* 0x28 */ 0xFF54, 0xFF60, 0xFF61, 0xFF62, 0xFF61, 0xFF63, 0xFFFF, 0xFF6A,
		/* 0x30 */ 0x0029, 0x0021, 0x0040, 0x0023, 0x0024, 0x0025, 0x005E, 0x0026,
		/* 0x38 */ 0x002A, 0x0028, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
		/* 0x40 */ 0x0000, 0x0041, 0x0042, 0x0043, 0x0044, 0x0045, 0x0046, 0x0047,
		/* 0x48 */ 0x0048, 0x0049, 0x004A, 0x004B, 0x004C, 0x004D, 0x004E, 0x004F,
		/* 0x50 */ 0x0050, 0x0051, 0x0052, 0x0053, 0x0054, 0x0055, 0x0056, 0x0057,
		/* 0x58 */ 0x0058, 0x0059, 0x005A, 0xFF6C, 0xFF6D, 0xFF67, 0x0000, 0x0000,
		/* 0x60 */ 0xFF9E, 0xFF9C, 0xFF99, 0xFF9B, 0xFF96, 0xFF9D, 0xFF98, 0xFF95,
		/* 0x68 */ 0xFF97, 0xFF9A, 0xFFAA, 0xFFAB, 0xFFAC, 0xFFAD, 0xFFAE, 0xFFAF,
		/* 0x70 */ 0xFFBE, 0xFFBF, 0xFFC0, 0xFFC1, 0xFFC2, 0xFFC3, 0xFFC4, 0xFFC5,
		/* 0x78 */ 0xFFC6, 0xFFC7, 0xFFC8, 0xFFC9, 0xFFCA, 0xFFCB, 0xFFCC, 0xFFCD,
		/* 0x80 */ 0xFFCE, 0xFFCF, 0xFFD0, 0xFFD1, 0xFFD2, 0xFFD3, 0xFFD4, 0xFFD5,
		/* 0x88 */ 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
		/* 0x90 */ 0xFF7F, 0xFF20, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
		/* 0x98 */ 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
		/* 0xA0 */ 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
		/* 0xA8 */ 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
		/* 0xB0 */ 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
		/* 0xB8 */ 0x0000, 0x0000, 0x003A, 0x002B, 0x003C, 0x005F, 0x003E, 0x003F,
		/* 0xC0 */ 0x007E, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
		/* 0xC8 */ 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
		/* 0xD0 */ 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
		/* 0xD8 */ 0x0000, 0x0000, 0x0000, 0x007B, 0x007C, 0x007D, 0x0022
    };

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::setmods()
{
	if (!m_event.live)
		return;
	OXTInputSetModifiers(querymods());
}

uint2 OXTScreenDC::querymods()
{
	if (lockmods)
		return OXTInputGetModifiers();
	uint2 state = 0;
	if (GetAsyncKeyState(VK_CONTROL) & 0x8000)
		state |= MS_CONTROL;
	if (GetAsyncKeyState(VK_MENU) & 0x8000)
		state |= MS_MOD1;
	if (GetAsyncKeyState(VK_SHIFT) & 0x8000)
		state |= MS_SHIFT;

	// MW-2006-03-20: Bug 3398 - the state of the caps-lock key should be the toggled state, not the *actual* state
	if (GetKeyState(VK_CAPITAL) & 0x0001)
		state |= MS_CAPS_LOCK;
	return state;
}

KeySym OXTScreenDC::getkeysym(WPARAM wParam, LPARAM lParam)
{
	KeySym keysym;

	// We need to update the modifier state here. If the current event being
	// processed is not live then we must rely on the state of OXTInputGetModifiers()
	// as it is. Otherwise, we must fetch the synchronous key state.
	if (m_event.live)
	{
		uint2 t_state = 0;
		if (GetKeyState(VK_CONTROL) & 0x8000)
			t_state |= MS_CONTROL;
		if (GetKeyState(VK_MENU) & 0x8000)
			t_state |= MS_MOD1;
		if (GetKeyState(VK_SHIFT) & 0x8000)
			t_state |= MS_SHIFT;
		if (GetKeyState(VK_CAPITAL) & 0x0001)
			t_state |= MS_CAPS_LOCK;
		OXTInputSetModifiers(t_state);
	}

	if (wParam <= VK_LAST)
		if (OXTInputGetModifiers() & MS_SHIFT || GetKeyState(VK_CAPITAL) & 0x1)
			keysym = shift_keysyms[wParam];
		else
			keysym = keysyms[wParam];
	else
		keysym = wParam;
	if (keysym == 0xFF0D && lParam & 0x01000000)
		keysym = 0xFF8D;
	return keysym;
}

bool OXTScreenDC::getkeysdown(OXTListRef& r_list)
{
	OXTAutoListRef t_list;
	if (!OXTListCreateMutable(',', &t_list))
		return false;

	BYTE keystates[256];
	if (GetKeyboardState((PBYTE)&keystates) == 0) // should use an async function?
	{
		r_list = OXTValueRetain(kOXTEmptyList);
		return true;
	}

	OXTInputSetModifiers(querymods());
	KeySym ksym;
	uint2 i;
	for (i = 0; i < 256; i++)
	{
		if (keystates[i] & 0x80)
		{
			ksym = i;
			if (i <= VK_LAST)
			{
				if (OXTInputGetModifiers() & MS_SHIFT || GetKeyState(VK_CAPITAL) & 0x1)
					ksym = shift_keysyms[i];
				else
					ksym = keysyms[i];
			}
			if (ksym > 0)
				if (!OXTListAppendInteger(*t_list, ksym))
					return false;
		}
	}
	return OXTListCopy(*t_list, r_list);
}

////////////////////////////////////////////////////////////////////////////////

void OXTScreenDC::HandleFocus(const MSG& p_message)
{
	if (!m_event.dispatch)
	{
		queueevent(p_message);
		return;
	}

	if (!OXTWindowsIsTraceWindow(p_message.hwnd))
	{
		if (p_message.message == WM_SETFOCUS)
		{
			OXTWindowsDrawable t_window(GetFocus());
			OXTdispatcher->wkfocus(&t_window);
		}
		else
		{
			OXTWindowsDrawable t_window(p_message.hwnd);
			OXTdispatcher->wkunfocus(&t_window);
		}
	}
	m_event.handled = True;
}

void OXTScreenDC::settyped(UINT p_key, uint32_t p_typed)
{
	if (p_key < 256)
		m_keyboard.typed[p_key] = p_typed;
}

// SN-2014-09-12: [[ Bug 13423 ]] The next character typed will follow a dead char. Sets the flag.
void OXTScreenDC::HandleDeadChar(const MSG& p_message)
{
	if (!m_event.dispatch)
	{
		queueevent(p_message);
		return;
	}

	m_keyboard.deadcharfollower = True;
	m_keyboard.charkey = 0;
	// Scripts are not told of the key itself, neither now nor when it is let go
	settyped(m_event.key, KEY_UP_SENT);
}

// UTF-16 or ANSI character has been received
static void copy_input(const MSG& p_message, int4 p_codepage, OXTStringRef& r_input)
{
	WCHAR t_char;
	t_char = LOWORD(p_message.wParam);

	if (IsWindowUnicode(p_message.hwnd))
	{
		// Window is Unicode; received characters are UTF-16
		OXTMust(OXTStringCreateWithChars((const unichar_t*)&t_char, 1, r_input));
	}
	else if (p_message.message == WM_IME_CHAR)
	{
		// The window isn't Unicode and the character came from an IME
		// Translate the characters to UTF-16
		unichar_t t_utf16[2] = {0, 0};
		uindex_t t_len;
		char multibytechar[3];
		multibytechar[0] =  HIBYTE((WORD)p_message.wParam) ;
		multibytechar[1] =  LOBYTE((WORD)p_message.wParam) ;
		multibytechar[2] = '\0';
		OXTU_multibytetounicode(multibytechar, 2, (char *)&t_utf16, 4,
			                     t_len,  OXTS_langidtocharset(LOWORD(GetKeyboardLayout(0))));
		OXTMust(OXTStringCreateWithChars(t_utf16, 2, r_input));
	}
	else
	{
		// Window isn't Unicode and the character came from something that wasn't an IME
		// Translate the characters to UTF-16
		WCHAR t_utf16;
		MultiByteToWideChar(p_codepage, 0, (const char *)&t_char, 1, &t_utf16, 1);
		OXTMust(OXTStringCreateWithChars((const unichar_t*)&t_utf16, 1, r_input));
	}
}

bool OXTScreenDC::HandleChar(MSG& x_message)
{
	// Don't bother processing if we're not dispatching
	if (!m_event.dispatch)
	{
		queueevent(x_message);
		return true;
	}
	
	// If the repeat count > 1 then we only process one event right now
	// and push a pending event onto the queue for the rest. This means that
	// 'flushEvents' can purge any repeated key messages.
	if (LOWORD(x_message.lParam) > 1)
	{
		MSG t_rest = x_message;
		t_rest.lParam = MAKELPARAM(LOWORD(x_message.lParam) - 1, HIWORD(x_message.lParam));
		queueevent(t_rest);
		x_message.lParam = MAKELPARAM(1, HIWORD(x_message.lParam));
	}

	KeySym keysym;
	// SN-2014-09-10: [[ Bug 13348 ]] The keysym is got as for the WM_KEYDOWN case
	if (m_event.keysym != 0)
		keysym = m_event.keysym;
	// It came without its key. (Return, Tab, Escape and Backspace have the same number as
	// characters and as keys, and only of those is the keysym used below.)
	else
		keysym = getkeysym(x_message.wParam, x_message.lParam);

	// MW-2010-11-17: [[ Bug 3892 ]] Ctrl+Alt can be the same as AltGr.
	//   If we have Ctrl+Alt set, we discard the modifiers
	if ((OXTInputGetModifiers() & (MS_CONTROL | MS_ALT)) == (MS_CONTROL | MS_ALT))
		OXTInputSetModifiers(0);

	// A character that takes two halves comes as two characters. Scripts get it as one.
	WCHAR t_first_half, t_half;
	t_first_half = m_keyboard.half;
	t_half = IsWindowUnicode(x_message.hwnd) ? LOWORD(x_message.wParam) : 0;
	m_keyboard.half = 0;
	if (IS_HIGH_SURROGATE(t_half))
	{
		m_keyboard.half = t_half;
		m_keyboard.charkey = m_event.key;
		settyped(m_event.key, KEY_UP_SENT);
		return true;
	}

	OXTAutoStringRef t_input;
	bool t_is_pair;
	t_is_pair = t_first_half != 0 && IS_LOW_SURROGATE(t_half);
	if (t_is_pair)
	{
		const unichar_t t_pair[2] = {t_first_half, t_half};
		OXTMust(OXTStringCreateWithChars(t_pair, 2, &t_input));
	}
	else
		copy_input(x_message, input_codepage, &t_input);

	// The key that it is from, and whether it is the second one that this key makes
	UINT t_key;
	t_key = m_event.key != 0 ? m_event.key : m_keyboard.charkey;
	bool t_is_second;
	t_is_second = m_event.key == 0 && t_key != 0 && !t_is_pair;
	m_keyboard.charkey = t_key;

	// What comes of an accent, and the second character of a key, have their keyUp at once
	bool t_up_at_once;
	t_up_at_once = m_keyboard.deadcharfollower || t_is_second;
	m_keyboard.deadcharfollower = False;

	// Translate the input character into its corresponding keysym
	codepoint_t t_codepoint = OXTStringGetCodepointAtIndex(*t_input, 0);
	bool t_is_control;
	t_is_control = !t_is_pair && iswcntrl(LOWORD(x_message.wParam));

	// What the keyUp of the key is to say. (Alt and a number make a character when Alt goes
	// up, so that is the end of it.)
	// SN-2014-09-10: [[ Bug 13348 ]] Only add the codepoint if it is not a control char
	if (!t_is_second)
	{
		if (t_up_at_once)
			settyped(t_key, KEY_UP_SENT);
		else if (m_event.keymove == KM_KEY_UP || (!t_is_pair && iswcntrl(t_codepoint)))
			settyped(t_key, 0);
		else
			settyped(t_key, t_codepoint);
	}

	KeySym t_keysym;

	// No need to send control characters as text
	if (t_is_control)
		t_keysym = keysym;
	// SN-2014-09-18: [[ MERGE-6_7_RC_2 ]] We accept the whole extended ASCII table
	else if (t_codepoint > 0xFF)
	{
		// This is a non-ASCII codepoint
		t_keysym = t_codepoint | XK_Class_codepoint;
	}
	else
	{
		// The keysym is ASCII; send as a compat keysym
		t_keysym = t_codepoint;
	}

	if (!OXTWindowsIsTraceWindow(x_message.hwnd))
	{
		OXTWindowsDrawable t_window(x_message.hwnd);

		// SN-2014-09-05: [[ Bug 13348 ]] Call the appropriate message
		//	 [[ MERGE-6_7_RC_2 ]] and add the KeyDown/Up in case we follow
		//   a dead-key started sequence
		// SN-2015-05-18: [[ Bug 15040 ]] We must send the char resulting
		//  from an Alt+<number> sequence.
		if (!m_event.live || m_event.keymove == KM_KEY_DOWN || t_up_at_once || t_is_pair || m_keyboard.isInAltPlusSequence)
		{
			// Pressing Alt starts a number-typing sequence.
			//  Otherwise, we are not in such a sequence - be it because a normal
			//  char has been typed, or because the sequence is terminated.
			m_keyboard.isInAltPlusSequence = (OXTInputGetModifiers() == MS_ALT);

			// We don't want to send any Key message for the "+" pressed
			//  to start the Alt+<number> sequence
			if (m_keyboard.isInAltPlusSequence
					|| (!OXTdispatcher->wkdown(&t_window, *t_input, t_keysym)
						&& x_message.message == WM_SYSCHAR))
				return false;
		}
			
		if (m_event.keymove == KM_KEY_UP || t_up_at_once)
			OXTdispatcher->wkup(&t_window, *t_input, t_keysym);

		m_event.handled = m_event.reset = True;
	}

	// SN-2015-05-18: [[ Bug 15040 ]] Make sure that it can't let be set to True
	m_keyboard.isInAltPlusSequence = False;
	return true;
}

bool OXTScreenDC::HandleKeyDown(const MSG& p_message)
{
	if (p_message.wParam == VK_CONTROL)
		return true;

	// Did the event come via OXTScreenDC::handle?
	KeySym keysym;
	if (m_event.keysym == 0) // event came from some other dispatch
		keysym = getkeysym(p_message.wParam, p_message.lParam);
	else
		keysym = m_event.keysym;

	if (OXTInputGetModifiers() & MS_CONTROL)
		if (p_message.wParam == VK_CANCEL || keysym == '.')
		{
			if (OXTEngineInterruptScript())
				m_event.abort = True;
		}

	if (!m_event.dispatch)
	{
		// Dispatch isn't currently enabled; accumulate to the event queue.
		queueevent(p_message);
		return true;
	}

	// SN-2014-09-18: [[ MERGE-6_7_RC_2 ]] Reaching here means that any
	// dead-key sequence is aborted. Reset the flag and the codepoint
	m_keyboard.deadcharfollower = False;
	m_keyboard.charkey = 0;
	settyped(p_message.wParam, 0);

	// SN-2015-05-18: [[ Bug 15040 ]] We do not want to send any key
	//  message if we are in an Alt+<number> sequence.
	if (OXTWindowsIsTraceWindow(p_message.hwnd) || m_keyboard.isInAltPlusSequence)
		return true;

	OXTWindowsDrawable t_window(p_message.hwnd);

	// The low word contains the repeat count
	uint2 count = LOWORD(p_message.lParam);
	while (count--)
	{
		// This is (effectively) equivalent to TranslateAccerator. If the key gets
		// handled at this stage, nothing further happens with it. Otherwise, it
		// gets re-dispatched as a character input message.
		//
		// Parts of the engine that care about keystrokes examine the keysym member.
		// Parts that want text only care about the string. Dispatch as stroke-only here.
		bool t_handled;
		t_handled = OXTdispatcher->wkdown(&t_window, kOXTEmptyString, keysym);

		// Some system key strokes have special behaviour provided by DefWindowProc
		if (!t_handled && p_message.message == WM_SYSKEYDOWN)
			return false;
		
		// If the repeat count was >1, simulate the corresponding key up messages
		if (count || p_message.lParam & 0x40000000)
			OXTdispatcher->wkup(&t_window, kOXTEmptyString, keysym);
	}
	m_event.handled = m_event.reset = True;
	return true;
}

void OXTScreenDC::HandleKeyUp(const MSG& p_message)
{
	if (!m_event.dispatch)
	{
		// Add to the event queue
		queueevent(p_message);
		return;
	}

	KeySym keysym = m_event.keysym;
	if (keysym == 0) // event came from some other dispatch
	{
		keysym = getkeysym(p_message.wParam, p_message.lParam);
		OXTInputSetEventTime(GetMessageTime());
	}

	// What the key typed when it went down: Windows does not say it again
	uint32_t t_typed = p_message.wParam < 256 ? m_keyboard.typed[p_message.wParam] : 0;
	settyped(p_message.wParam, 0);
	m_keyboard.charkey = 0;
	if (t_typed == KEY_UP_SENT)
	{
		// SN-2014-09-18: [[ MERGE-6_7_RC_2 ]] SYSKEYUP shall pass
		if (p_message.message != WM_SYSKEYUP)
			return;
		t_typed = 0;
	}

	if (OXTWindowsIsTraceWindow(p_message.hwnd))
		return;

	OXTAutoStringRef t_string;
	if (t_typed != 0)
	{
		unichar_t t_pair[2];
		uindex_t t_char_count;
		t_char_count = OXTStringCodepointToSurrogates(t_typed, t_pair);
		OXTMust(OXTStringCreateWithChars(t_pair, t_char_count, &t_string));
	}
	else
		t_string = kOXTEmptyString;

	// SN-2015-05-18: [[ Bug 15040 ]] We don't send any key message
	//  if we are in an Alt+<number> sequence.
	m_keyboard.isInAltPlusSequence = (OXTInputGetModifiers() == MS_ALT);
	if (!m_keyboard.isInAltPlusSequence)
	{
		OXTWindowsDrawable t_window(p_message.hwnd);
		OXTdispatcher->wkup(&t_window, *t_string, keysym);
	}
	m_event.handled = m_event.reset = True;
}

////////////////////////////////////////////////////////////////////////////////

// What the input method has for the field: one of its two texts
static bool copy_composition(HIMC p_context, DWORD p_which, OXTStringRef& r_string)
{
	// (A number below 0 says that the input method has no such text, or can't give it)
	LONG t_length;
	t_length = ImmGetCompositionStringW(p_context, p_which, NULL, 0);
	if (t_length <= 0)
	{
		r_string = OXTValueRetain(kOXTEmptyString);
		return true;
	}

	OXTAutoArray<unichar_t> t_chars;
	if (!t_chars . New(t_length / sizeof(unichar_t)))
		return false;

	// (It says how much of it there is now)
	t_length = ImmGetCompositionStringW(p_context, p_which, t_chars . Ptr(), t_length);
	return OXTStringCreateWithChars(t_chars . Ptr(), t_length > 0 ? t_length / sizeof(unichar_t) : 0, r_string);
}

bool OXTScreenDC::HandleComposition(const MSG& p_message)
{
	// Because the Win32-provided controls are not in use, proper display of IME
	// text is the responsibility of the engine instead of the operating system.
	if (!OXTInterfaceControlSettings() . allow_inline_input)
		return false;
	
	// No point doing any IME work if there isn't an active field (IME is not
	// allowed for shortcuts, accelerators, etc)
	OXTField *t_field = OXTField::getactive();
	if (p_message.message != WM_IME_COMPOSITION || t_field == nil)
		return true;

	// On Windows, IME input can be divided into three parts:
	//	Composition string
	//	Result string
	//	Cursor
	//
	// The composition string is the text that the IME system has provisionally
	// guessed to be the desired text. It is normally displayed with an underline.
	//
	// The results string is the text that has been accepted as correct.
	//
	// The cursor specifies where in the text the insertion cursor should appear.
	//
	// Note that the Windows IME model allows both the result string and the
	// composition string to be presented simultaneously.
	HIMC hIMC;
	uint16_t t_cursorpos;
	hIMC = ImmGetContext(p_message.hwnd);

	// Update the compose cursor position
	// TODO: pay attention to the CS_INSERTCHAR and CS_NOMOVECARET flags
	if (!hIMC)
		return true;
	t_cursorpos = LOWORD(ImmGetCompositionStringW(hIMC, GCS_CURSORPOS, NULL, 0));
	// The position is in UTF-16 code units, as field indices are (it
	// was doubled when they counted bytes), as on macOS and Linux.
	t_field->setcompositioncursoroffset(t_cursorpos);

	if (p_message.lParam & GCS_RESULTSTR)
	{
		// A result string has been provided. Stop composition and display it.
		t_field->stopcomposition(True, False);
		
		OXTAutoStringRef t_string;
		if (OXTOrTellScript(copy_composition(hIMC, GCS_RESULTSTR, &t_string)))
			t_field->finsertnew(FT_IMEINSERT, *t_string, 0);

		// (A handler of the messages about the text may have deleted the field, or
		// gone to another one)
		t_field = OXTField::getactive();
	}

	if (p_message.lParam & GCS_COMPSTR && t_field != nil)
	{
		// A composition string has been provided. Start composition
		t_field->startcomposition();
		
		OXTAutoStringRef t_string;
		if (OXTOrTellScript(copy_composition(hIMC, GCS_COMPSTR, &t_string)))
			t_field->finsertnew(FT_IMEINSERT, *t_string, 0);
	}

	ImmReleaseContext(p_message.hwnd, hIMC);
	return true;
}

// sent when IME opens windows: where they go
void OXTScreenDC::HandleInputMethodWindow(const MSG& p_message)
{
	switch (p_message.wParam)
	{
	case  IMN_OPENCANDIDATE:
		{
			HIMC hIMC = ImmGetContext(p_message.hwnd);
			DWORD imeprop = ImmGetProperty(GetKeyboardLayout(0), IGP_PROPERTY);
			if (imeprop & IME_PROP_AT_CARET)
			{
				OXTField *t_field = OXTField::getactive();
				if (t_field != nil)
				{
					uint1 i;
					for (i = 0; i < 4; i++)
					{
						OXTRectangle r;
						CANDIDATEFORM cdf;
						cdf.dwIndex = i;
						cdf.dwStyle = CFS_CANDIDATEPOS;
						t_field->getcompositionrect(r, -1);
						cdf.ptCurrentPos.x = r.x;
						cdf.ptCurrentPos.y = r.y + r.height + 32;
						cdf.rcArea.right = 1;
						cdf.rcArea.left = r.x;
						cdf.rcArea.top = r.y + r.height + 32;
						cdf.rcArea.bottom = 1;
						ImmSetCandidateWindow(hIMC, &cdf);
					}
				}
			}
		}
		break;
	case IMN_SETOPENSTATUS:
		{
			COMPOSITIONFORM cpf;
			HIMC hIMC = ImmGetContext(p_message.hwnd);
			cpf.dwStyle = CFS_DEFAULT;
			cpf.ptCurrentPos.x = 0;
			cpf.ptCurrentPos.y = 0;
			ImmSetCompositionWindow(hIMC, &cpf);
			ImmReleaseContext(p_message.hwnd, hIMC);
		}
		break;
	}
}

void OXTScreenDC::activateIME(Boolean activate)
{}

void OXTScreenDC::clearIME(Window w)
{
	HIMC hIMC = ImmGetContext((HWND)w->handle.window);
	ImmNotifyIME(hIMC, NI_COMPOSITIONSTR, CPS_CANCEL, 0);
	ImmReleaseContext((HWND)w->handle.window,hIMC);
}

void OXTScreenDC::closeIME()
{}
