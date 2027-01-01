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

// What the keys do in a field on the Mac (fieldkeys.cpp has the other systems')

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "field.h"
#include "inputstate.h"

////////////////////////////////////////////////////////////////////////////////

struct OXTKeyBinding
{
	unsigned key : 16;
	unsigned modifiers : 8;
	Field_translations action : 8;
};

#define MK_NONE 0
#define MK_ANY 0xff
#define MK_SHIFT 0x01
#define MK_CMD 0x02
#define MK_CTRL 0x04
#define MK_OPT 0x08
#define MK_IGNORE_SHIFT 0x80

static OXTKeyBinding s_mac_keybindings[] =
{
	// Selection
	{ XK_A, MK_CMD | MK_IGNORE_SHIFT, FT_SELECTALL },
	{ XK_a, MK_CMD | MK_IGNORE_SHIFT, FT_SELECTALL },

	// Insertion
	{ XK_Tab, MK_ANY, FT_TAB },
	{ XK_Return, MK_ANY, FT_PARAGRAPH },
	{ XK_KP_Enter, MK_ANY, FT_PARAGRAPH },
	{ XK_O, MK_CTRL, FT_PARAGRAPHAFTER },
	{ XK_o, MK_CTRL, FT_PARAGRAPHAFTER },

	// Clipboard
	{ XK_C, MK_CMD | MK_IGNORE_SHIFT, FT_COPY },
	{ XK_c, MK_CMD | MK_IGNORE_SHIFT, FT_COPY },
	{ XK_X, MK_CMD | MK_IGNORE_SHIFT, FT_CUT },
	{ XK_x, MK_CMD | MK_IGNORE_SHIFT, FT_CUT },
	{ XK_V, MK_CMD | MK_IGNORE_SHIFT, FT_PASTE },
	{ XK_v, MK_CMD | MK_IGNORE_SHIFT, FT_PASTE },
	{ XK_Y, MK_CMD | MK_IGNORE_SHIFT, FT_PASTE },
	{ XK_y, MK_CMD | MK_IGNORE_SHIFT, FT_PASTE },
	{ XK_Z, MK_CMD | MK_IGNORE_SHIFT, FT_UNDO },
	{ XK_z, MK_CMD | MK_IGNORE_SHIFT, FT_UNDO },

	// Scroll Wheel
	{ XK_WheelDown, MK_ANY, FT_SCROLLDOWN },
	{ XK_WheelUp, MK_ANY, FT_SCROLLUP },
	{ XK_WheelLeft, MK_ANY, FT_SCROLLLEFT },
	{ XK_WheelRight, MK_ANY, FT_SCROLLRIGHT },

	// Local Navigation
	{ XK_P, MK_CTRL | MK_IGNORE_SHIFT, FT_UP },
	{ XK_p, MK_CTRL | MK_IGNORE_SHIFT, FT_UP },
	{ XK_Up, MK_NONE | MK_IGNORE_SHIFT, FT_UP },
	{ XK_Up, MK_CMD | MK_IGNORE_SHIFT, FT_BOF },
	{ XK_Up, MK_CTRL, FT_SCROLLPAGEUP },
	{ XK_Up, MK_OPT | MK_IGNORE_SHIFT, FT_BACKPARA },
	{ XK_A, MK_CTRL | MK_IGNORE_SHIFT, FT_BOP },
	{ XK_a, MK_CTRL | MK_IGNORE_SHIFT, FT_BOP },

	{ XK_N, MK_CTRL | MK_IGNORE_SHIFT, FT_DOWN },
	{ XK_n, MK_CTRL | MK_IGNORE_SHIFT, FT_DOWN },
	{ XK_Down, MK_NONE | MK_IGNORE_SHIFT, FT_DOWN },
	{ XK_Down, MK_CMD | MK_IGNORE_SHIFT, FT_EOF },
	{ XK_Down, MK_CTRL, FT_SCROLLPAGEDOWN },
	{ XK_Down, MK_OPT | MK_IGNORE_SHIFT, FT_FORWARDPARA },
	{ XK_E, MK_CTRL | MK_IGNORE_SHIFT, FT_EOP },
	{ XK_e, MK_CTRL | MK_IGNORE_SHIFT, FT_EOP },

	{ XK_B, MK_CTRL | MK_IGNORE_SHIFT, FT_BACKCHAR },
	{ XK_b, MK_CTRL | MK_IGNORE_SHIFT, FT_BACKCHAR },
	{ XK_B, MK_CTRL | MK_OPT | MK_IGNORE_SHIFT, FT_BACKWORD },
	{ XK_b, MK_CTRL | MK_OPT | MK_IGNORE_SHIFT, FT_BACKWORD },
	{ XK_Left, MK_NONE | MK_IGNORE_SHIFT, FT_LEFTCHAR },
	{ XK_Left, MK_CMD | MK_IGNORE_SHIFT, FT_BOL },
	{ XK_Left, MK_CTRL | MK_IGNORE_SHIFT, FT_BOL },
	{ XK_Left, MK_OPT | MK_IGNORE_SHIFT, FT_LEFTWORD },

	{ XK_F, MK_CTRL | MK_IGNORE_SHIFT, FT_FORWARDCHAR },
	{ XK_f, MK_CTRL | MK_IGNORE_SHIFT, FT_FORWARDCHAR },
	{ XK_F, MK_CTRL | MK_OPT | MK_IGNORE_SHIFT, FT_FORWARDWORD },
	{ XK_f, MK_CTRL | MK_OPT | MK_IGNORE_SHIFT, FT_FORWARDWORD },
	{ XK_Right, MK_NONE | MK_IGNORE_SHIFT, FT_RIGHTCHAR },
	{ XK_Right, MK_CMD | MK_IGNORE_SHIFT, FT_EOL },
	{ XK_Right, MK_CTRL | MK_IGNORE_SHIFT, FT_EOL },
	{ XK_Right, MK_OPT | MK_IGNORE_SHIFT, FT_RIGHTWORD },

	// Global Navigation
	{ XK_Prior, MK_NONE, FT_SCROLLPAGEUP },
	{ XK_Prior, MK_SHIFT, FT_PAGEUP },
	{ XK_Prior, MK_OPT | MK_IGNORE_SHIFT, FT_PAGEUP },

	{ XK_Home, MK_NONE, FT_SCROLLTOP },
	{ XK_Home, MK_SHIFT, FT_BOF },

	{ XK_Next, MK_NONE, FT_SCROLLPAGEDOWN },
	{ XK_Next, MK_SHIFT, FT_PAGEDOWN },
	{ XK_Next, MK_OPT | MK_IGNORE_SHIFT, FT_PAGEDOWN },

	{ XK_End, MK_NONE, FT_SCROLLBOTTOM },
	{ XK_End, MK_SHIFT, FT_EOF },

	// Forward Deletion
	{ XK_Delete, MK_NONE, FT_DELFCHAR },
	{ XK_Delete, MK_OPT, FT_DELFWORD },
	{ XK_D, MK_CTRL, FT_DELFCHAR },
	{ XK_d, MK_CTRL, FT_DELFCHAR },
	{ XK_K, MK_CTRL, FT_DELEOP },
	{ XK_k, MK_CTRL, FT_DELEOP },

	// Backward Deletion
	// PM-2015-09-16: [[ Bug 15934 ]] Make sure pressing Backspace key works as expected, even if Shift key is down
	{ XK_BackSpace, MK_IGNORE_SHIFT, FT_DELBCHAR },
	{ XK_BackSpace, MK_CMD, FT_DELBOL },
	{ XK_BackSpace, MK_CTRL, FT_DELBSUBCHAR },
	{ XK_BackSpace, MK_OPT, FT_DELBWORD },
	{ XK_BackSpace, MK_OPT | MK_CTRL, FT_DELBWORD },

	// Misc
	{ XK_L, MK_CTRL, FT_CENTER },
	{ XK_l, MK_CTRL, FT_CENTER },
	{ XK_T, MK_CTRL, FT_TRANSPOSE },
	{ XK_t, MK_CTRL, FT_TRANSPOSE },

	// END
	{ 0, 0, (Field_translations)0 }
};

static Field_translations lookup_mac_keybinding(KeySym p_key, uint32_t p_modifiers)
{
	// Translate old modifiers to Mac-specific ones
	uint32_t t_mk_modifiers;
	t_mk_modifiers = 0;
	if ((p_modifiers & MS_SHIFT) != 0)
		t_mk_modifiers |= MK_SHIFT;
	if ((p_modifiers & MS_CONTROL) != 0)
		t_mk_modifiers |= MK_CMD;
	if ((p_modifiers & MS_MAC_CONTROL) != 0)
		t_mk_modifiers |= MK_CTRL;
	if ((p_modifiers & MS_MOD1) != 0)
		t_mk_modifiers |= MK_OPT;
	
	for(uint32_t i = 0; s_mac_keybindings[i] . key != 0; i++)
		if (s_mac_keybindings[i] . key == p_key)
		{
			uint32_t t_key_modifiers;
			t_key_modifiers = s_mac_keybindings[i] . modifiers;
			if (t_key_modifiers == MK_ANY)
				return s_mac_keybindings[i] . action;
			
			if ((t_key_modifiers & MK_IGNORE_SHIFT) == 0)
			{
				if (t_key_modifiers == t_mk_modifiers)
					return s_mac_keybindings[i] . action;
			}
			else
			{
				t_key_modifiers &= ~MK_IGNORE_SHIFT;
				if (t_key_modifiers == (t_mk_modifiers & ~MK_SHIFT))
					return s_mac_keybindings[i] . action;
			}
		}
	
	return FT_UNDEFINED;
}

bool OXTField::getkeyfunction(KeySym key, OXTStringRef p_string, Field_translations& r_function)
{
	r_function = lookup_mac_keybinding(key, OXTInputGetModifiers());
	return r_function != FT_UNDEFINED || (OXTInputGetModifiers() & (MS_CONTROL | MS_MAC_CONTROL)) == 0;
}
