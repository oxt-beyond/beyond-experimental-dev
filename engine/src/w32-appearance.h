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

#ifndef __MC_W32_APPEARANCE__
#define __MC_W32_APPEARANCE__

// The appearance of Windows, light or dark: the colours that the engine keeps for it, the
// title bars of the windows, and what happens when the user changes it

// Sets the kept colours for the appearance that Windows has now
void MCWin32UpdateSystemColors(void);

// Has Windows draw the title bar of this window dark, or light
void MCWin32SetWindowDarkMode(HWND hwnd, bool dark_mode);

// The invisible window has heard from Windows that a setting was changed (WM_SETTINGCHANGE).
// The setting's name comes as the window takes its strings
void MCWin32SystemSettingChanged(HWND p_window, const void *p_setting);

// The engine found another appearance than the one that its colours were set for, and told
// itself (CWM_APPEARANCE_CHANGED)
void MCWin32SystemAppearanceWasFound(void);

#endif
