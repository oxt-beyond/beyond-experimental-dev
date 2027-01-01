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

// What the keys do in a field, on every system but the Mac (mac-fieldkeys.cpp)

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "field.h"
#include "inputstate.h"
#include "interface-settings.h"

////////////////////////////////////////////////////////////////////////////////

// What a key does without a modifier, and with the control key, the alt key, and both
struct Keytranslations
{
	uint4 keysym;
	uint1 functions[4];
};

static const Keytranslations s_emacs_keys[] =
{
	{XK_Home, {FT_HOME, FT_FOCUSFIRST, FT_HOME, FT_FOCUSFIRST}},
	{XK_Left, {FT_LEFTCHAR, FT_LEFTWORD, FT_LEFTCHAR, FT_FOCUSPREV}},
	{XK_Up, {FT_UP, FT_FOCUSPREV, FT_UP, FT_FOCUSPREV}},
	{XK_Right, {FT_RIGHTCHAR, FT_RIGHTWORD, FT_RIGHTCHAR, FT_FOCUSNEXT}},
	{XK_Down, {FT_DOWN, FT_FOCUSNEXT, FT_DOWN, FT_FOCUSNEXT}},
	{XK_Prior, {FT_PAGEUP, FT_PAGEUP, FT_PAGEUP, FT_PAGEUP}},
	{XK_Next, {FT_PAGEDOWN, FT_PAGEDOWN, FT_PAGEDOWN, FT_PAGEDOWN}},
	{XK_Select, {FT_END, FT_FOCUSLAST, FT_END, FT_FOCUSLAST}},
	{XK_End, {FT_END, FT_FOCUSLAST, FT_END, FT_FOCUSLAST}},
	{XK_BackSpace, {FT_DELBCHAR, FT_DELBWORD, FT_UNDO, FT_UNDEFINED}},
	{XK_Delete, {FT_DELBCHAR, FT_DELBWORD, FT_UNDO, FT_UNDEFINED}},
	{XK_Insert, {FT_UNDEFINED, FT_COPY, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_Tab, {FT_TAB, FT_TAB, FT_TAB, FT_TAB}},
	{XK_KP_Tab, {FT_TAB, FT_TAB, FT_TAB, FT_TAB}},
	{XK_Return, {FT_PARAGRAPH, FT_FOCUSNEXT, FT_PARAGRAPH, FT_FOCUSNEXT}},
	{XK_KP_Enter, {FT_PARAGRAPH, FT_FOCUSNEXT, FT_PARAGRAPH, FT_FOCUSNEXT}},
	{XK_A, {FT_UNDEFINED, FT_BOL, FT_BOS, FT_LEFTPARA}},
	{XK_a, {FT_UNDEFINED, FT_BOL, FT_BOS, FT_LEFTPARA}},
	{XK_B, {FT_UNDEFINED, FT_LEFTCHAR, FT_UNDEFINED, FT_LEFTWORD}},
	{XK_b, {FT_UNDEFINED, FT_LEFTCHAR, FT_UNDEFINED, FT_LEFTWORD}},
	{XK_D, {FT_UNDEFINED, FT_DELFCHAR, FT_DELFWORD, FT_UNDEFINED}},
	{XK_d, {FT_UNDEFINED, FT_DELFCHAR, FT_DELFWORD, FT_UNDEFINED}},
	{XK_E, {FT_UNDEFINED, FT_EOL, FT_EOS, FT_RIGHTPARA}},
	{XK_e, {FT_UNDEFINED, FT_EOL, FT_EOS, FT_RIGHTPARA}},
	{XK_F, {FT_UNDEFINED, FT_RIGHTCHAR, FT_UNDEFINED, FT_RIGHTWORD}},
	{XK_f, {FT_UNDEFINED, FT_RIGHTCHAR, FT_UNDEFINED, FT_RIGHTWORD}},
	{XK_H, {FT_UNDEFINED, FT_DELBCHAR, FT_UNDEFINED, FT_DELBWORD}},
	{XK_h, {FT_UNDEFINED, FT_DELBCHAR, FT_UNDEFINED, FT_DELBWORD}},
	{XK_K, {FT_UNDEFINED, FT_CUTLINE, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_k, {FT_UNDEFINED, FT_CUTLINE, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_L, {FT_UNDEFINED, FT_CENTER, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_l, {FT_UNDEFINED, FT_CENTER, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_N, {FT_UNDEFINED, FT_DOWN, FT_UNDEFINED, FT_DOWN}},
	{XK_n, {FT_UNDEFINED, FT_DOWN, FT_UNDEFINED, FT_DOWN}},
	{XK_P, {FT_UNDEFINED, FT_UP, FT_UNDEFINED, FT_UP}},
	{XK_p, {FT_UNDEFINED, FT_UP, FT_UNDEFINED, FT_UP}},
	{XK_V, {FT_UNDEFINED, FT_PAGEDOWN, FT_PAGEUP, FT_BOF}},
	{XK_v, {FT_UNDEFINED, FT_PAGEDOWN, FT_PAGEUP, FT_BOF}},
	{XK_Y, {FT_UNDEFINED, FT_PASTE, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_y, {FT_UNDEFINED, FT_PASTE, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_bracketleft, {FT_UNDEFINED, FT_BOL, FT_LEFTPARA, FT_BOF}},
	{XK_bracketright, {FT_UNDEFINED, FT_EOL, FT_RIGHTPARA, FT_EOF}},
	{XK_osfHelp, {FT_HELP, FT_HELP, FT_HELP, FT_HELP}},
	{XK_osfCut, {FT_CUT, FT_CUT, FT_CUT, FT_CUT}},
	{XK_osfCopy, {FT_COPY, FT_COPY, FT_COPY, FT_COPY}},
	{XK_osfPaste, {FT_PASTE, FT_PASTE, FT_PASTE, FT_PASTE}},
	{XK_osfUndo, {FT_UNDO, FT_UNDO, FT_UNDO, FT_UNDO}},
	{XK_WheelDown, {FT_SCROLLDOWN, FT_UNDEFINED, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_WheelUp, {FT_SCROLLUP, FT_UNDEFINED, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_WheelLeft, {FT_SCROLLLEFT, FT_UNDEFINED, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_WheelRight, {FT_SCROLLRIGHT, FT_UNDEFINED, FT_UNDEFINED, FT_UNDEFINED}},
	{0x0000, {FT_UNDEFINED, FT_UNDEFINED, FT_UNDEFINED, FT_UNDEFINED}},
};

static const Keytranslations s_std_keys[] =
{
	{XK_Home, {FT_BOL, FT_BOF, FT_BOF, FT_FOCUSFIRST}},
	{XK_Left, {FT_LEFTCHAR, FT_LEFTWORD, FT_LEFTCHAR, FT_FOCUSPREV}},
	{XK_Up, {FT_UP, FT_BOF, FT_UP, FT_FOCUSPREV}},
	{XK_Right, {FT_RIGHTCHAR, FT_RIGHTWORD, FT_RIGHTCHAR, FT_FOCUSNEXT}},
	{XK_Down, {FT_DOWN, FT_EOF, FT_DOWN, FT_FOCUSNEXT}},
	{XK_Prior, {FT_PAGEUP, FT_PAGEUP, FT_PAGEUP, FT_PAGEUP}},
	{XK_Next, {FT_PAGEDOWN, FT_PAGEDOWN, FT_PAGEDOWN, FT_PAGEDOWN}},
	{XK_Select, {FT_END, FT_FOCUSLAST, FT_END, FT_FOCUSLAST}},
	{XK_End, {FT_EOL, FT_EOF, FT_EOF, FT_FOCUSLAST}},
	{XK_BackSpace, {FT_DELBCHAR, FT_DELBWORD, FT_UNDO, FT_UNDEFINED}},
	{XK_Delete, {FT_DELFCHAR, FT_DELFWORD, FT_UNDO, FT_UNDEFINED}},
	{XK_Insert, {FT_UNDEFINED, FT_COPY, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_Tab, {FT_TAB, FT_TAB, FT_TAB, FT_TAB}},
	{XK_Return, {FT_PARAGRAPH, FT_FOCUSNEXT, FT_PARAGRAPH, FT_FOCUSNEXT}},
	{XK_KP_Enter, {FT_PARAGRAPH, FT_FOCUSNEXT, FT_PARAGRAPH, FT_FOCUSNEXT}},
	{XK_A, {FT_UNDEFINED, FT_SELECTALL, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_a, {FT_UNDEFINED, FT_SELECTALL, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_C, {FT_UNDEFINED, FT_COPY, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_c, {FT_UNDEFINED, FT_COPY, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_V, {FT_UNDEFINED, FT_PASTE, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_v, {FT_UNDEFINED, FT_PASTE, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_X, {FT_UNDEFINED, FT_CUT, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_x, {FT_UNDEFINED, FT_CUT, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_Z, {FT_UNDEFINED, FT_UNDO, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_z, {FT_UNDEFINED, FT_UNDO, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_osfHelp, {FT_HELP, FT_HELP, FT_HELP, FT_HELP}},
	{XK_osfCut, {FT_CUT, FT_CUT, FT_CUT, FT_CUT}},
	{XK_osfCopy, {FT_COPY, FT_COPY, FT_COPY, FT_COPY}},
	{XK_osfPaste, {FT_PASTE, FT_PASTE, FT_PASTE, FT_PASTE}},
	{XK_osfUndo, {FT_UNDO, FT_UNDO, FT_UNDO, FT_UNDO}},
	{XK_WheelDown, {FT_SCROLLDOWN, FT_UNDEFINED, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_WheelUp, {FT_SCROLLUP, FT_UNDEFINED, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_WheelLeft, {FT_SCROLLLEFT, FT_UNDEFINED, FT_UNDEFINED, FT_UNDEFINED}},
	{XK_WheelRight, {FT_SCROLLRIGHT, FT_UNDEFINED, FT_UNDEFINED, FT_UNDEFINED}},
	{0x0000, {FT_UNDEFINED, FT_UNDEFINED, FT_UNDEFINED, FT_UNDEFINED}},
};

////////////////////////////////////////////////////////////////////////////////

static Field_translations trans_lookup(const Keytranslations table[], KeySym key, uint2 modifiers)
{
	uint2 i = 0;
	while (table[i].keysym != 0)
	{
		if (table[i].keysym == key)
			return (Field_translations)table[i].functions[modifiers];
		i++;
	}
	return FT_UNDEFINED;
}

bool OXTField::getkeyfunction(KeySym key, OXTStringRef p_string, Field_translations& r_function)
{
	uint2 mods = (OXTInputGetModifiers() >> 1) & 0x3;

	if (key == XK_Insert && (OXTInputGetModifiers() & MS_SHIFT) != 0)
		r_function = FT_PASTE;
	else
		r_function = trans_lookup(OXTInterfaceControlSettings() . emacs_key_bindings ? s_emacs_keys : s_std_keys, key, mods);
	if (r_function == FT_UNDEFINED && OXTInputGetModifiers() & (MS_CONTROL | MS_MOD1))
		return false;
	if (r_function != FT_UNDEFINED || !OXTStringIsEmpty(p_string))
		stopcomposition(False, True);
	return true;
}
