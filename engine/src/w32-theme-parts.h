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

#ifndef __MC_W32_THEME_PARTS__
#define __MC_W32_THEME_PARTS__

#include "mctheme.h"

////////////////////////////////////////////////////////////////////////////////

// The numbers that the visual style of Windows has for a control, or for a part of one, and
// for the state that it is in. (Its class is in w32-theme-classes.h.) They are both 0 for
// what is only drawn in its parts, as a scrollbar is. Returns false for what the style has no
// number for.
bool MCWin32ThemeGetPartAndState(const MCWidgetInfo& p_info, int4& r_part, int4& r_state);

////////////////////////////////////////////////////////////////////////////////

#endif
