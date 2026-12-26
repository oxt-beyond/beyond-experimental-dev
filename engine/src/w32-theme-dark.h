/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

#ifndef __MC_W32_THEME_DARK__
#define __MC_W32_THEME_DARK__

#include "mctheme.h"

////////////////////////////////////////////////////////////////////////////////

// The visual style that Windows gives to programs is light, whatever the appearance is that
// the user has chosen. (Its own dark controls are not for others.) So in the dark appearance
// the engine draws some controls itself, in greys that go with a dark window.

// Whether the user has chosen the dark one. (This reads the registry)
bool MCWin32ThemeIsDark(void);

// What is drawn next has this grey, from 0 for black to 255 for white
void MCWin32ThemeSetGrey(MCDC *p_dc, uint2 p_level);

// Draws a control, or a part of one, if it is one of these and the appearance is dark.
// Returns false, and has drawn nothing, for what the style of Windows draws.
bool MCWin32ThemeDrawDark(MCDC *p_dc, const MCWidgetInfo& p_info, const MCRectangle& p_rect);

////////////////////////////////////////////////////////////////////////////////

#endif
