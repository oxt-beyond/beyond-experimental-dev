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

// The appearance of Windows, light or dark: the colours that the engine keeps for it, the
// title bars of the windows, and what happens when the user changes it
#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "globals.h"
#include "interface-settings.h"
#include "osspec.h"
#include "platform-internal.h"
#include "stack.h"
#include "stacklst.h"

#include "w32-appearance.h"
#include "w32dc.h"

////////////////////////////////////////////////////////////////////////////////

//-- tperry 11th October 2025
// Dark mode support for Windows 10 build 17763+
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1
#define DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1 19
#endif

typedef HRESULT (WINAPI *DwmSetWindowAttributePtr)(HWND hwnd, DWORD dwAttribute, LPCVOID pvAttribute, DWORD cbAttribute);
static HMODULE s_dwmapi_library = NULL;
static bool s_dwmapi_loaded = false;
static DwmSetWindowAttributePtr s_dwm_set_window_attribute = NULL;

// Loads dwmapi.dll once and resolves the entry point used here, which callers
// check for NULL.
static void s_ensure_dwmapi(void)
{
	if (s_dwmapi_loaded)
		return;
	s_dwmapi_loaded = true;

	s_dwmapi_library = LoadLibraryA("dwmapi.dll");
	if (s_dwmapi_library == NULL)
		return;

	//-- tperry 11th October 2025
	// Load DwmSetWindowAttribute for dark mode support
	s_dwm_set_window_attribute = (DwmSetWindowAttributePtr)GetProcAddress(s_dwmapi_library, "DwmSetWindowAttribute");
}

//-- tperry 4th November 2025
// Update system colors based on current dark/light mode
// This affects unset colors (objects without explicit backgroundColor/foregroundColor)
//
// OXT-Beyond: these colours are kept, while everything else asks Windows
// for the appearance each time it draws (getsystemappearance reads the
// registry). They were set when the engine started and were to be set again
// when Windows said the appearance had changed (WM_SETTINGCHANGE
// "ImmersiveColorSet"), but that notice was never acted on (its name was
// read as a wide string in a window that gets an ANSI one:
// MCWin32SystemSettingChanged). So once the appearance changed while the engine ran, the
// two disagreed until it was started again: a push button and an option
// menu, which the dark appearance fills with the kept background
// (MCNativeTheme::drawwidget), stayed light grey under the dark
// appearance's white words, a white button with white text (richmond62,
// Windows 10, openxtalk.org p=26224; measured in 0.2.7 by
// tools/ci/dark_switch_check.py), in windows whose title bars stayed
// light. Now the notice is read as it comes, and the colours remember the
// appearance they were set for besides: whoever reads the appearance tells
// them what it found (MCWin32FollowSystemAppearance), and when it is the
// other one they are set again at once, and the windows are brought up to
// date from the message loop (CWM_APPEARANCE_CHANGED), which also sends
// systemAppearanceChanged. Whichever of the two comes first does the work,
// once for each change (MCWin32SystemAppearanceIsStale).
static bool s_system_colors_set = false;
static bool s_system_colors_dark = false;
// (true while MCWin32UpdateSystemColors itself asks for the appearance)
static bool s_system_colors_updating = false;
// (true from the moment CWM_APPEARANCE_CHANGED is posted until the colours
// are next updated)
static bool s_system_appearance_pending = false;
// (true while a page is printed: MCScreenDC::forcelightappearance)
static bool s_light_appearance_forced = false;

// OXT-Beyond: the kept colours that things are drawn in: the background, and
// the grey of frames and of what is disabled. They are the light ones while a
// page is printed, whichever appearance the colours were set for
static void MCWin32SetDrawingColors(bool p_is_dark)
{
	MCScreenDC *t_screen = (MCScreenDC *)MCscreen;
	
	if (p_is_dark && !s_light_appearance_forced)
	{
		// Dark mode: background = RGB(32,32,32)
		t_screen->background_pixel.red = t_screen->background_pixel.green = t_screen->background_pixel.blue = 0x2020;
		
		//-- tperry 11th November 2025: Set gray_pixel for disabled items (RGB 137,137,137)
		t_screen->gray_pixel.red = t_screen->gray_pixel.green = t_screen->gray_pixel.blue = 0x8989;
	}
	else
	{
		// Light mode: background = RGB(240,240,240)
		t_screen->background_pixel.red = t_screen->background_pixel.green = t_screen->background_pixel.blue = 0xF0F0;
		
		//-- tperry 11th November 2025: Set gray_pixel for light mode (used by opaque buttons)
		t_screen->gray_pixel.red = t_screen->gray_pixel.green = t_screen->gray_pixel.blue = 0x8080;
	}
	t_screen->zero_pixel = t_screen->background_pixel;
}

static void MCWin32SetSystemColors(bool p_is_dark)
{
	MCScreenDC *t_screen = (MCScreenDC *)MCscreen;
	
	MCWin32SetDrawingColors(p_is_dark);
	
	// And those that are a script's to change (the brushColor, the penColor
	// and the selectionHandleColor), which a page leaves as they are: the
	// background again, and a foreground that is white in dark mode, black
	// in light mode
	MCColor t_background;
	t_background.red = t_background.green = t_background.blue = p_is_dark ? 0x2020 : 0xF0F0;
	const MCColor& t_foreground = p_is_dark ? t_screen->white_pixel : t_screen->black_pixel;
	MCInterfaceChangePaintColors(t_foreground, t_background);
	
	MCSystemColorSettings t_colors;
	t_colors = MCInterfaceSystemColorSettings();
	t_colors . selection_handle_color = t_foreground;
	MCInterfaceChangeSystemColors(t_colors);
	s_system_colors_set = true;
	s_system_colors_dark = p_is_dark;
}

void MCWin32UpdateSystemColors(void)
{
	// Use the same function that 'the systemAppearance' uses
	MCSystemAppearance t_appearance;
	s_system_colors_updating = true;
	MCscreen->getsystemappearance(t_appearance);
	s_system_colors_updating = false;
	
	MCWin32SetSystemColors(t_appearance == kMCSystemAppearanceDark);
	s_system_appearance_pending = false;
}

// OXT-Beyond: a page that is printed is drawn in the light appearance
// (MCPrinter::DoPrint). Whoever asks for the appearance is told it is light
// (getsystemappearance), and the kept colours are the light ones; what was
// kept for the screen comes back with them. Nothing here is a change of
// Windows' appearance: no window is drawn again and no message is sent
bool MCScreenDC::forcelightappearance(bool p_force)
{
	bool t_was_forced;
	t_was_forced = s_light_appearance_forced;
	if (p_force != t_was_forced)
	{
		s_light_appearance_forced = p_force;
		if (s_system_colors_set)
			MCWin32SetDrawingColors(s_system_colors_dark);
	}
	return t_was_forced;
}

// OXT-Beyond: whether getsystemappearance is to say light whatever Windows
// has. Not to the two functions here that keep the colours in step with
// Windows, which are to have what it has
static bool MCWin32LightAppearanceIsForced(void)
{
	return s_light_appearance_forced && !s_system_colors_updating;
}

// OXT-Beyond: called with the appearance Windows has now, by whoever has
// just read it (MCScreenDC::getsystemappearance, 'the systemAppearance').
// Does nothing until the colours have been set once, or while they are for
// that appearance, which is every time but the first after a change that
// the engine has not been told of.
static void MCWin32FollowSystemAppearance(bool p_is_dark)
{
	if (s_system_colors_updating || !s_system_colors_set || s_system_colors_dark == p_is_dark)
		return;
	
	// What is being drawn now takes the right colours
	MCWin32SetSystemColors(p_is_dark);
	
	// The title bars, what the windows already show and the message to the
	// scripts wait for the message loop: this may be the middle of a redraw
	if (s_system_appearance_pending)
		return;
	HWND t_window = ((MCScreenDC *)MCscreen)->getinvisiblewindow();
	if (t_window != NULL && PostMessageW(t_window, CWM_APPEARANCE_CHANGED, 0, 0))
		s_system_appearance_pending = true;
}

// OXT-Beyond: whether Windows' appearance is now another than the one the
// colours were last set for. Windows' notice asks before it does anything:
// it is sent for more than a change of the appearance and may come more
// than once for one change, and the windows and the scripts are to hear of
// each change once. (When the engine found the change first, the colours
// are already set and CWM_APPEARANCE_CHANGED is on its way to do the rest.)
static bool MCWin32SystemAppearanceIsStale(void)
{
	MCSystemAppearance t_appearance;
	s_system_colors_updating = true;
	MCscreen->getsystemappearance(t_appearance);
	s_system_colors_updating = false;
	
	return !s_system_colors_set || s_system_colors_dark != (t_appearance == kMCSystemAppearanceDark);
}

//-- tperry 4th November 2025
// Set dark mode attribute on window title bar
void MCWin32SetWindowDarkMode(HWND hwnd, bool dark_mode)
{
	s_ensure_dwmapi();
	if (s_dwm_set_window_attribute == NULL)
		return;
	
	// Try the newer attribute first (Windows 10 20H1+)
	BOOL value = dark_mode ? TRUE : FALSE;
	HRESULT hr = s_dwm_set_window_attribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &value, sizeof(value));
	
	// Fall back to older attribute for Windows 10 1809-1909
	if (FAILED(hr))
	{
		s_dwm_set_window_attribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1, &value, sizeof(value));
	}
}

//-- tperry 11th October 2025
// Windows implementation of getsystemappearance - detect dark mode from registry
void MCScreenDC::getsystemappearance(MCSystemAppearance &r_appearance)
{
	// OXT-Beyond: light while a page is printed (forcelightappearance)
	if (MCWin32LightAppearanceIsForced())
	{
		r_appearance = kMCSystemAppearanceLight;
		return;
	}

	// Check Windows registry for dark mode setting. Only AppsUseLightTheme is
	// read: it is the "app mode" setting that applications follow;
	// SystemUsesLightTheme is the one for the taskbar and the Start menu.
	bool t_is_dark = false;
	HKEY hKey;
	
	if (RegOpenKeyExW(HKEY_CURRENT_USER, 
		L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
		0, KEY_READ, &hKey) == ERROR_SUCCESS)
	{
		DWORD value = 1; // Default to light mode
		DWORD size = sizeof(DWORD);
		
		// Check AppsUseLightTheme (0 = dark, 1 = light)
		if (RegQueryValueExW(hKey, L"AppsUseLightTheme", NULL, NULL, (LPBYTE)&value, &size) == ERROR_SUCCESS)
		{
			t_is_dark = (value == 0);
		}
		
		RegCloseKey(hKey);
	}
	
	// OXT-Beyond: the colours the engine keeps for the appearance follow
	// what is read here, so that they cannot be for the other one while
	// something is drawn (MCWin32FollowSystemAppearance)
	MCWin32FollowSystemAppearance(t_is_dark);
	
	r_appearance = t_is_dark ? kMCSystemAppearanceDark : kMCSystemAppearanceLight;
}

////////////////////////////////////////////////////////////////////////////////

// OXT-Beyond: what the engine does when Windows' appearance (light or dark)
// has changed: the colours it keeps for the appearance are set again,
// every stack's title bar follows and the stack is drawn again, and the
// scripts are told (systemAppearanceChanged). It was the body of the
// WM_SETTINGCHANGE "ImmersiveColorSet" case of MCWindowProc
// (w32dcw32.cpp). It is done when Windows' notice finds the appearance
// changed (MCWin32SystemSettingChanged), and when the engine itself found
// it changed and no notice has brought it up to date since
// (MCWin32SystemAppearanceWasFound).
static void MCWin32SystemAppearanceChanged(void)
{
	// Dark mode changed - update system colors for unset objects
	MCWin32UpdateSystemColors();
	
	// Update all stack window title bars
	MCSystemAppearance t_appearance;
	MCscreen->getsystemappearance(t_appearance);
	bool t_dark_mode = (t_appearance == kMCSystemAppearanceDark);
	
	MCStacknode *t_node = MCstacks->topnode();
	if (t_node != NULL)
	{
		MCStacknode *t_start = t_node;
		do
		{
			MCStack *t_stack = t_node->getstack();
			if (t_stack != NULL && t_stack->getwindow() != NULL)
			{
				HWND t_hwnd = (HWND)t_stack->getwindow()->handle.window;
				if (t_hwnd != NULL)
				{
					MCWin32SetWindowDarkMode(t_hwnd, t_dark_mode);
					// Force title bar redraw
					SetWindowPos(t_hwnd, NULL, 0, 0, 0, 0,
						SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
					// Force window content redraw to show new colors
					InvalidateRect(t_hwnd, NULL, TRUE);
					// Mark stack as needing redraw
					t_stack->dirtyall();
				}
			}
			t_node = t_node->next();
		}
		while (t_node != t_start);
	}
	
	// Notify the engine that system appearance has changed
	// This will trigger systemAppearanceChanged message
	MCPlatformCallbackSendSystemAppearanceChanged();
}

//-- tperry 11th October 2025
// Check if this is a theme/personalization change (dark mode toggle)
//
// OXT-Beyond: the setting's name comes as the window takes its strings, and
// the engine's own window, the only one that is told here, is an ANSI one
// (MCdummy: CreateWindowA of a class made with RegisterClassA). Up to 0.2.7
// the name was always read as a wide string, which an ANSI
// "ImmersiveColorSet" never equals, so the notice was never acted on: no
// colours, no title bars and no systemAppearanceChanged when Windows was
// switched while the engine ran. The notice is also sent for more than the
// appearance and may come more than once, so the work is done when the
// appearance is no longer the one the colours were set for.
void MCWin32SystemSettingChanged(HWND p_window, const void *p_setting)
{
	if (p_setting == NULL)
		return;
	bool t_color_set;
	if (IsWindowUnicode(p_window))
		t_color_set = wcscmp((LPCWSTR)p_setting, L"ImmersiveColorSet") == 0;
	else
		t_color_set = strcmp((LPCSTR)p_setting, "ImmersiveColorSet") == 0;
	if (t_color_set && MCWin32SystemAppearanceIsStale())
		MCWin32SystemAppearanceChanged();
}

void MCWin32SystemAppearanceWasFound(void)
{
	// (the colours may have been updated since it was posted)
	if (s_system_appearance_pending)
		MCWin32SystemAppearanceChanged();
}
