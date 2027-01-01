/* Copyright (C) 2027 OXT-Beyond contributors.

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

#include "gtest/gtest.h"

#include "prefix.h"

#if defined(TARGET_PLATFORM_MACOS_X)

#include <Cocoa/Cocoa.h>

#include "globdefs.h"
#include "interface-settings.h"
#include "interface-settings-change.h"
#include "platform.h"

// The colours that the Mac gives what has none of its own, where there is no app: in the server's
// engine, whose pages make pictures of cards. They were all black, the card and the words on it.

namespace
{

class mac_colors : public testing::Test
{
protected:
	void SetUp() override
	{
		m_app = NSApp;
		NSApp = nil;
		m_has_window_color = OXTInterfaceWindowSettings() . use_system_window_color;
	}

	void TearDown() override
	{
		OXTInterfaceChangeSettings() . windows . use_system_window_color = m_has_window_color;
		NSApp = m_app;
	}

	// Its green, from 0 to 255 (and -1 where the system has none)
	static int green_of(OXTPlatformControlType p_type, OXTPlatformThemeProperty p_property, OXTPlatformControlState p_state = kOXTPlatformControlStateNormal)
	{
		OXTColor t_color = {0, 0, 0};
		if (!OXTPlatformGetControlThemePropColor(p_type, kOXTPlatformControlPartNone, p_state, p_property, t_color))
			return -1;
		return t_color . green >> 8;
	}

private:
	NSApplication *m_app = nil;
	bool m_has_window_color = false;
};

} // namespace

TEST_F(mac_colors, are_the_light_ones_where_there_is_no_app)
{
	EXPECT_EQ(255, green_of(kOXTPlatformControlTypeInputField, kOXTPlatformThemePropertyBackgroundColor));
	EXPECT_EQ(0, green_of(kOXTPlatformControlTypeInputField, kOXTPlatformThemePropertyTextColor));
	EXPECT_EQ(0, green_of(kOXTPlatformControlTypeButton, kOXTPlatformThemePropertyTextColor));
	EXPECT_LT(128, green_of(kOXTPlatformControlTypeInputField, kOXTPlatformThemePropertyBackgroundColor, kOXTPlatformControlStateSelected));
	for (bool t_has_window_color : { false, true })
	{
		OXTInterfaceChangeSettings() . windows . use_system_window_color = t_has_window_color;
		EXPECT_LT(200, green_of(kOXTPlatformControlTypeWindow, kOXTPlatformThemePropertyBackgroundColor)) << t_has_window_color;
	}
}

#endif
