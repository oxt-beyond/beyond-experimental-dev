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

#ifndef __LNX_APPEARANCE_H__
#define __LNX_APPEARANCE_H__

////////////////////////////////////////////////////////////////////////////////

// The desktop's light or dark setting, for the systemAppearance while a script follows it (the
// useDesktopAppearance). It is only ever read: nothing here changes how the engine draws, which
// follows the theme of GTK.

// Whether the desktop is set to dark. (This needs GTK)
bool MCLinuxDesktopPrefersDark(void);

// To be called once GTK has a theme: what it is called is compared with later names
void MCLinuxAppearanceStart(void);

// To be called when GTK says that it has another theme. A desktop that is switched between
// light and dark changes it, so scripts get the message systemAppearanceChanged, as on macOS
// and on Windows: the IDE makes its palettes anew, which took their colours from the theme. It
// is only sent when the theme's name is another, and not for one that is in use already
void MCLinuxAppearanceThemeHasChanged(void);

// Whether the name of a theme has "dark" in it, in any case (Adwaita-dark, Yaru-dark, ...)
bool MCLinuxThemeNameSaysDark(const char *p_name);

////////////////////////////////////////////////////////////////////////////////

#endif
