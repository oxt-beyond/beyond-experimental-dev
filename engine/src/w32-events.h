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

#ifndef __OXT_W32_EVENTS__
#define __OXT_W32_EVENTS__

// What the engine remembers from one message of Windows to the next, for the window
// procedure (w32dcw32.cpp), the keyboard (w32-keyboard.cpp) and the mouse
// (w32-mouse.cpp). OXTScreenDC has one of each.

// SN-2014-09-10: [[ Bug 13348 ]] We need to know what was intended (key down or key up)
// when WM_[SYS|IME_]CHAR is triggered (it seems like WM_KEYUP events are only translated 
// to WM_CHAR when the key is kept pressed).
enum KeyMove
{
	KM_KEY_DOWN,
	KM_KEY_UP,
	KM_NO_KEY_MOVE
};

// The message that is being dealt with. It is as it is here for one that does not come
// through OXTScreenDC::handle, because Windows sends it at once.
struct OXTWindowsEventState
{
	// Whether scripts may run for it now. If not, it waits for its turn.
	Boolean dispatch = False;
	// Whether the script that waits is to stop
	Boolean abort = False;
	Boolean reset = False;
	Boolean handled = False;
	// Whether it has just come, and has not waited for its turn
	Boolean live = False;
	// SN-2014-09-10: [[ Bug 13348 ]] KeyMove added to the stateinfo of the event
	KeyMove keymove = KM_KEY_DOWN;
	KeySym keysym = 0;
	// The key that goes down or up (VK_...), also when the message is about the character
	// that it makes. 0 for a character that comes without a key.
	UINT key = 0;
};

const uint32_t KEY_UP_SENT = 0xFFFFFFFF;

struct OXTWindowsKeyboardState
{
	// What each key typed when it went down, which its keyUp says again: a character, 0
	// for none, or KEY_UP_SENT when it has had its keyUp at once
	uint32_t typed[256] = {0};
	// The key that the last character came from. A second one that comes without a key is
	// from it as well: an accent and a letter that it does not go with, or a key that has
	// two characters, as some of an Arabic keyboard do.
	UINT charkey = 0;
	// The first half of a character that takes two (one beyond 16 bits)
	WCHAR half = 0;
	// SN-2014-09-12: [[ Bug 13423 ]] Keeps whether a the next char follows a dead char
	Boolean deadcharfollower = False;
	// SN-2015-05-18: [[ Bug 15040 ]] Keep an indication if we are in an Alt+<number>
	//  sequence. We don't want to send any keyDown/Up message (same as dead chars).
	Boolean isInAltPlusSequence = False;
};

struct OXTWindowsMouseState
{
	// The window that also gets what the mouse does outside of it, while a button is down
	HWND capturehwnd = NULL;
	// The button that went down last, or 0 when one has gone up since
	uint2 lastdown = 0;
	// The buttons that are down so for the second time of a double click (the first
	// button is the first bit, as in OXTInputGetButtons())
	uint2 doubledown = 0;
	// The button whose last click was a double click, or 0, and when that was: its next
	// one can be the third
	uint2 doubleclick = 0;
	uint4 clicktime = 0;
	// The buttons that are down as far as their messages have come. OXTInputGetButtons()
	// has those that are down as far as scripts have been told: what comes while a script
	// runs waits for its turn.
	uint2 down = 0;
	// The buttons that a script has looked at itself since it was told of them, and has
	// seen that they are up
	uint2 seenup = 0;
	// Whether a drag has begun since the button went down
	Boolean dragclick = False;
	// How often scripts have been told of a move or a button
	uint4 told = 0;
	// The window that it was in at its last move (NULL: in none of ours since)
	HWND window = NULL;
	// How many buttons scripts press just now: one, and those that a handler of that one
	// presses. Where the mouse itself was on the screen when the first of them began, and
	// whether it rests there since.
	uint32_t presses = 0;
	POINT rest = {0, 0};
	bool rests = false;
	// What Windows has said of it meanwhile, if these have a window: which one it is over, and
	// where in that
	MSG restcursor = {};
	MSG restmove = {};
};

// The window of a message, as the rest of the engine has them
struct OXTWindowsDrawable: public _Drawable
{
	explicit OXTWindowsDrawable(HWND p_window)
	{
		type = DC_WINDOW;
		handle.window = (OXTSysWindowHandle)p_window;
	}
};

// Which button the message is about, and whether it went down (for the second time of a
// double click?) or up. False if it is about something else.
bool OXTWindowsGetButton(UINT p_message, uint2& r_button, bool& r_down, bool& r_twice);

// Whether it is the window whose messages are not for scripts (a debugger's)
bool OXTWindowsIsTraceWindow(HWND p_window);

#endif
