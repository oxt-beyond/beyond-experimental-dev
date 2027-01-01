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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "button.h"
#include "context.h"
#include "oxttheme.h"
#include "uidc.h"

#include "globals.h"

// The face that a Mac draws for a button (facecolors.cpp has the rest)

////////////////////////////////////////////////////////////////////////////////

/* OXT-Beyond: the face that a Mac draws under the words of this button
 * (mac-theme-draw.mm): a push button's, standard or bevelled, and a pulldown
 * menu's with its border, where the button has no background colour or
 * pattern of its own; an option menu's and a combo box's; and that of a tab
 * which is not the one selected.
 *
 * In the light appearance it is white, or nearly (a tab, a bevelled button),
 * whatever colour the window has, and so it is for a printer. In the dark one
 * a tab's is dark, and the others' are clear, white at a quarter over what is
 * behind the button and at a twentieth if it is bevelled: a push button's is
 * 91,91,91 on the window's own 37,37,37, and 191,221,191 on a stack's
 * 170,210,170, where the appearance's white words could not be read. A
 * disabled button or menu that is not bevelled is half as white in the dark,
 * and clear in the light too, where it is white at a half: 135,136,144 on a
 * stack's 14,17,32, which its grey words cannot be told from. (Measured on
 * macOS 15 and 26, which draw the same.)
 *
 * False for a clear one when what is behind cannot be told
 * (getbehindcolor), for the default button of the active app, which is
 * drawn in the accent colour with white words (draw), for every other
 * button, and off the Mac. r_from_owner: whether what is behind a clear one
 * is a colour that the window takes from the stack that owns its own. */
bool OXTButton::getmacface(OXTContextType p_type, OXTColor &r_face, bool &r_from_owner)
{
	r_from_owner = false;
	if (!IsMacLFAM() || menucontrol != MENUCONTROL_NONE)
		return false;

	uint2 i;
	bool t_own_back = getcindex(DI_BACK, i) || getpindex(DI_BACK, i);
	bool t_tab = false;
	bool t_bevelled = false;
	if (getstyleint(flags) == F_MENU)
	{
		t_tab = menumode == WM_TOP_LEVEL;
		bool t_pulldown = menumode == WM_PULLDOWN && (flags & F_SHOW_BORDER) && borderwidth != 0 && !t_own_back;
		if (!t_tab && !t_pulldown && menumode != WM_OPTION && menumode != WM_COMBO)
			return false;
	}
	else if (!standardbtn() || t_own_back)
		return false;
	else if (getstyleint(flags) != F_STANDARD)
		t_bevelled = true;
	else if ((state & CS_SHOW_DEFAULT) && !(flags & F_DISABLED) && OXTUIDC::isapplicationactive())
		return false;

	extern bool OXTPlatformGetSystemAppearanceIsDark(void);
	bool t_dark = p_type != CONTEXT_TYPE_PRINTER && OXTPlatformGetSystemAppearanceIsDark();
	if (t_tab)
	{
		// (OXTMacThemeDrawTab)
		r_face . red = r_face . green = r_face . blue = t_dark ? 0x3333 : 0xEDED;
		return true;
	}
	bool t_disabled = (flags & F_DISABLED) != 0;
	if (!t_dark && (!t_disabled || t_bevelled))
	{
		r_face = OXTscreen -> getwhite();
		return true;
	}

	// (the share of white over what is behind, one part in t_share)
	uint2 t_share;
	if (t_bevelled)
		t_share = 20;
	else if (!t_dark)
		t_share = 2;
	else
		t_share = t_disabled ? 8 : 4;

	OXTColor t_behind;
	if (!getbehindcolor(p_type, t_behind, &r_from_owner, true))
		return false;
	r_face . red = t_behind . red + (0xFFFF - t_behind . red) / t_share;
	r_face . green = t_behind . green + (0xFFFF - t_behind . green) / t_share;
	r_face . blue = t_behind . blue + (0xFFFF - t_behind . blue) / t_share;
	return true;
}

////////////////////////////////////////////////////////////////////////////////
