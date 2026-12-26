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

#ifndef __MC_W32_THEME_CLASSES__
#define __MC_W32_THEME_CLASSES__

#include "mctheme.h"

#include <uxtheme.h>

////////////////////////////////////////////////////////////////////////////////

// The visual style of Windows, as UxTheme.dll gives it to programs: by classes, one for
// each kind of control, and in each class by parts and by the states that they can be in.

// What is used of that library
struct MCWin32ThemeLibrary
{
	decltype(&OpenThemeData) open_class;
	decltype(&CloseThemeData) close_class;
	decltype(&DrawThemeBackground) draw_background;
	decltype(&GetThemeBackgroundContentRect) get_content_rect;
	decltype(&GetThemePartSize) get_part_size;
	decltype(&GetThemeBackgroundRegion) get_region;
};

// Loads it when it is first asked for. It is nil on a Windows that has none
const MCWin32ThemeLibrary *MCWin32ThemeGetLibrary(void);

////////////////////////////////////////

enum MCWin32ThemeClass
{
	kMCWin32ThemeClassButton,
	kMCWin32ThemeClassComboBox,
	kMCWin32ThemeClassEdit,
	kMCWin32ThemeClassProgress,
	kMCWin32ThemeClassScrollbar,
	kMCWin32ThemeClassSpin,
	kMCWin32ThemeClassTab,
	kMCWin32ThemeClassTooltip,
	kMCWin32ThemeClassTrackbar,

	kMCWin32ThemeClassCount,

	// What no class draws
	kMCWin32ThemeClassNone = kMCWin32ThemeClassCount,
};

// The class that draws a control, or a part of one
MCWin32ThemeClass MCWin32ThemeGetClassOf(Widget_Type p_type);

// The classes of the style that Windows has now. Each is opened when it is first asked
// for. When Windows changes its style all are closed, and then opened from the new one.
class MCWin32ThemeClasses
{
public:
	explicit MCWin32ThemeClasses(const MCWin32ThemeLibrary *p_library)
		: m_library(p_library)
	{
	}
	~MCWin32ThemeClasses(void) { Close(); }

	MCWin32ThemeClasses(const MCWin32ThemeClasses&) = delete;
	MCWin32ThemeClasses& operator = (const MCWin32ThemeClasses&) = delete;

	// (NULL while the style has none, as with a high contrast theme of an old Windows)
	HTHEME Get(MCWin32ThemeClass p_class);
	void Close(void);

private:
	const MCWin32ThemeLibrary *m_library;
	HTHEME m_classes[kMCWin32ThemeClassCount] = {};
};

////////////////////////////////////////////////////////////////////////////////

#endif
