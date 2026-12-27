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


#include "gtest/gtest.h"

#include "prefix.h"

// (the engine of a server prints nothing)
#if defined(TARGET_PLATFORM_MACOS_X) && !defined(MODE_SERVER)

#include <Cocoa/Cocoa.h>

#include "engine_with_objects.h"

#include "button.h"
#include "context.h"
#include "graphics.h"
#include "graphicscontext.h"
#include "mctheme.h"
#include "osxtheme.h"
#include "util.h"

////////////////////////////////////////////////////////////////////////////////

// What is drawn on paper, which is white, while the Mac is in its dark appearance. How it
// looks as a whole is for tools/ci/theme_check.py.

extern bool MCPlatformGetSystemAppearanceIsDark(void);

namespace
{

class Paper: public MCGraphicsContext
{
public:
	explicit Paper(MCGContextRef p_context)
		: MCGraphicsContext(p_context)
	{
	}

	MCContextType gettype(void) const override
	{
		return CONTEXT_TYPE_PRINTER;
	}
};

} // namespace

class mac_paper: public EngineWithObjects
{
protected:
	void SetUp() override
	{
		EngineWithObjects::SetUp();
		m_appearance = [[[NSApplication sharedApplication] appearance] retain];
		if (@available(macOS 10.14, *))
			[NSApp setAppearance: [NSAppearance appearanceNamed: NSAppearanceNameDarkAqua]];
	}

	void TearDown() override
	{
		[NSApp setAppearance: m_appearance];
		[m_appearance release];
		EngineWithObjects::TearDown();
	}

	// The green of the words of a button with tabs
	static uint2 WordsOf(MCButton *p_button, uint2 p_which, MCContextType p_type)
	{
		MCColor t_color = {};
		MCPatternRef t_pattern = nil;
		int2 x, y;
		EXPECT_TRUE(p_button -> getforecolor(p_which, False, p_which == DI_PSEUDO_BUTTON_TEXT_SEL, t_color, t_pattern, x, y, p_type, p_button));
		return t_color . green;
	}

private:
	NSAppearance *m_appearance = nil;
};

TEST_F(mac_paper, the_words_of_the_chosen_tab_are_dark)
{
	if (!MCPlatformGetSystemAppearanceIsDark())
		GTEST_SKIP() << "this Mac has no dark appearance";

	MCExecContext ctxt;
	MCStack *t_stack = make_stack();
	MCButton *t_button = new MCButton;
	t_button -> setparent(t_stack);
	t_button -> SetStyle(ctxt, F_MENU);
	t_button -> setmenumode(WM_TOP_LEVEL);
	EXPECT_LT(WordsOf(t_button, DI_PSEUDO_BUTTON_TEXT_SEL, CONTEXT_TYPE_PRINTER), 0x4000);
	EXPECT_GT(WordsOf(t_button, DI_PSEUDO_BUTTON_TEXT_SEL, CONTEXT_TYPE_SCREEN), 0xC000);
	remove(t_button);
	delete t_stack;
}

TEST_F(mac_paper, what_has_the_focus_has_no_ring)
{
	const MCRectangle t_rect = MCU_make_rect(10, 10, 60, 30);
	for (bool t_on_paper : { true, false })
	{
		MCGContextRef t_context = nullptr;
		ASSERT_TRUE(MCGContextCreate(80, 50, true, t_context));
		{
			MCNativeTheme t_theme;
			if (t_on_paper)
			{
				Paper t_paper(t_context);
				EXPECT_TRUE(t_theme . drawfocusborder(&t_paper, t_rect, t_rect));
			}
			else
			{
				MCGraphicsContext t_screen(t_context);
				EXPECT_TRUE(t_theme . drawfocusborder(&t_screen, t_rect, t_rect));
			}
		}
		MCGImageRef t_picture = nullptr;
		EXPECT_TRUE(MCGContextCopyImage(t_context, t_picture));
		MCGContextRelease(t_context);
		ASSERT_NE(nullptr, t_picture);
		uint32_t t_pixel = 0;
		EXPECT_TRUE(MCGImageGetPixel(t_picture, 11, 25, t_pixel));
		MCGImageRelease(t_picture);
		EXPECT_EQ(t_on_paper, t_pixel == 0);
	}
}

#endif
