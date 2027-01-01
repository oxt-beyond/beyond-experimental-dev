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
#include "dispatch.h"
#include "oxttheme.h"
#include "platform.h"
#include "uidc.h"

#include "globals.h"

// The face of a button in a web page (facecolors.cpp has the rest)

////////////////////////////////////////////////////////////////////////////////

/* OXT-Beyond: the web engine has no theme that draws controls: its
 * OXTWebTheme (em-theme.cpp) does not load, so OXTThemeGetCurrent() is NULL there, and
 * a push button or a tab panel with no colour of its own was filled with the
 * colour it inherits, the card's (or its group's or stack's). Windows, the
 * Mac and Linux draw both with their theme, in its own face, whatever the
 * card's colour; on the web a card's backgroundColor (or backgroundPattern)
 * filled every push button, default button and tab panel on it (TerryL,
 * openxtalk.org p=25957 and p=26095, the web IDE on Windows 11).
 *
 * True with the web theme's face (em-theme.cpp: 240,240,240, or 32,32,32 on
 * a page that follows a dark browser) for an opaque push button (a standard
 * button, threeD, its border shown, no shadow, not a menu's item) or a tab
 * panel, with no background colour or pattern of its own, whose words can
 * be read on that face as the WCAG asks of words (4.5): it is then filled
 * with the face in place of the inherited colour, the button's hilited fill
 * aside. A stack, card and group that set no colour give their controls that
 * face already, so they look as before; so does a button whose words could
 * not be read on the face (white words of a dark card: they keep its
 * colour), a rectangle button (Windows' theme has none either), and every
 * control off the web. Only the drawing changes: the effective
 * backgroundColor is still the inherited one. */
bool OXTButton::getwebthemeface(OXTContextType p_type, OXTColor &r_face)
{
	if (OXTThemeGetCurrent() != NULL || OXTThemeGetLook() == LF_MOTIF || !(flags & F_OPAQUE))
		return false;
	uint2 t_style = getstyleint(flags);
	bool t_push = t_style == F_STANDARD && (flags & F_3D) && (flags & F_SHOW_BORDER) &&
	              !(flags & F_SHADOW) && !(flags & F_AUTO_ARM);
	bool t_tabs = t_style == F_MENU && menumode == WM_TOP_LEVEL;
	if (!t_push && !t_tabs)
		return false;
	uint2 i;
	if (getcindex(DI_BACK, i) || getpindex(DI_BACK, i))
		return false;
	if (!parent.IsValid())
		return false;

	OXTColor t_face;
	OXTPlatformControlType t_type;
	OXTPlatformControlPart t_part;
	OXTPlatformControlState t_state;
	OXTPlatformThemeProperty t_prop;
	OXTPlatformThemePropertyType t_prop_type;
	if (!getthemeselectorsforprop(P_BACK_COLOR, t_type, t_part, t_state, t_prop, t_prop_type) ||
	    !OXTPlatformGetControlThemePropColor(t_type, t_part, OXTPlatformControlState(t_state & ~kOXTPlatformControlStateSelected), t_prop, t_face))
		return false;

	// The words, their own colour or the one they inherit: the enabled
	// one, so that a disabled button (grey words) is filled as an enabled
	// one is. The first foregroundColor from the button up to its stack,
	// as getforecolor finds it, else the theme's words for the button with
	// its disabled state left out. getforecolor gives a disabled button or
	// group's words the theme's grey (6D6D6D, or the screen's grey) instead,
	// which reads on the light face (4.53) but not on the dark one (3.15):
	// until 0.2.7-rc.6.17's web check, a disabled push button on a coloured
	// card in a dark browser kept the card's colour
	OXTColor t_words;
	bool t_have_words = false;
	if (getcindex(DI_FORE, i))
	{
		t_words = colors[i];
		t_have_words = true;
	}
	else if (getpindex(DI_FORE, i))
		return false;
	for (OXTObject *t_object = parent; !t_have_words && t_object != nil && t_object != OXTdispatcher; t_object = t_object -> getparent())
	{
		if (t_object -> getcindex(DI_FORE, i))
		{
			t_words = t_object -> getcolors()[i];
			t_have_words = true;
		}
		else if (t_object -> getpindex(DI_FORE, i))
			return false;
	}
	if (!t_have_words &&
	    (!getthemeselectorsforprop(P_FORE_COLOR, t_type, t_part, t_state, t_prop, t_prop_type) ||
	     !OXTPlatformGetControlThemePropColor(t_type, t_part, OXTPlatformControlState(t_state & ~(kOXTPlatformControlStateDisabled | kOXTPlatformControlStateSelected)), t_prop, t_words)))
		return false;
	if (OXTObjectColorContrast(t_words, t_face) < 4.5)
		return false;

	r_face = t_face;
	return true;
}

////////////////////////////////////////////////////////////////////////////////
