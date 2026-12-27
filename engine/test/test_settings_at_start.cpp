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

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "globals.h"
#include "engine-settings.h"
#include "exec.h"
#include "exec-interface.h"
#include "files-settings.h"
#include "image.h"
#include "imagelist.h"
#include "interface-settings.h"
#include "redraw.h"
#include "securemode.h"
#include "sellst.h"
#include "stack.h"
#include "stackfileformat.h"
#include "stacklst.h"
#include "startup.h"
#include "uidc.h"
#include "urlresult.h"
#include "util.h"

#include <string>
#include <vector>

// An engine can start in a process that had one before: Android keeps the
// process of an app that was closed, and the engine's library loaded in it, so
// the variables are not made again. X_clear_globals (globals.cpp) gives them
// the values that they have in a new process.
//
// Here are the settings that scripts make and that one file of the engine
// keeps. Each begins as it always has, and begins so again, whatever the
// scripts of the engine before left in it.

// (exec-interface2.cpp: the cursor of an id. For the busy cursor's, the next
// of its eight pictures)
extern void MCInterfaceSetCursor(MCExecContext& ctxt, uinteger_t& r_id, bool p_is_default, MCCursorRef& r_cursor);

namespace
{

class settings_at_start : public ::testing::Test
{
protected:
	void SetUp() override
	{
		ASSERT_TRUE(MCInitialize());
		m_ctxt = new MCExecContext(nil, nil, nil);
		start();
	}

	void TearDown() override
	{
		end();
		delete m_ctxt;
		MCFinalize();
	}

	// What an engine does for these settings as it starts...
	void start(const char *p_engine = "/folder/engine")
	{
		X_clear_globals();
		MCStartupSetEnginePath(MCSTR(p_engine));
		MCPatternsInitialize();
		MCselected = new MCSellist;
		MCstacks = new MCStacklist(true);
		// (that of an engine without windows)
		MCscreen = new MCUIDC;
		MCInterfaceInitialize(*m_ctxt);
	}

	// ...and to be rid of what they need, as it ends. The settings stay as they
	// are: the next start is what sets them
	void end(void)
	{
		delete MCscreen;
		MCscreen = nil;
		delete MCstacks;
		MCstacks = nil;
		delete MCselected;
		MCselected = nil;
		MCPatternsFinalize();
		MCStartupFinalize();
	}

	template<typename T>
	void begins_again(void (*p_get)(MCExecContext&, T&), void (*p_set)(MCExecContext&, T), T p_begins, T p_other)
	{
		T t_value = p_other;
		p_get(*m_ctxt, t_value);
		EXPECT_EQ(p_begins, t_value);

		p_set(*m_ctxt, p_other);
		p_get(*m_ctxt, t_value);
		EXPECT_EQ(p_other, t_value);

		end();
		start();
		p_get(*m_ctxt, t_value);
		EXPECT_EQ(p_begins, t_value);
	}

	void begins_again(void (*p_get)(MCExecContext&, bool&), void (*p_set)(MCExecContext&, bool), bool p_begins)
	{
		begins_again<bool>(p_get, p_set, p_begins, !p_begins);
	}

	static std::string text(MCStringRef p_string)
	{
		return p_string == nil ? "(none)" : MCStringGetCString(p_string);
	}

	std::string text_of(void (*p_get)(MCExecContext&, MCStringRef&))
	{
		MCAutoStringRef t_text;
		p_get(*m_ctxt, &t_text);
		return text(*t_text);
	}

	void begins_again(void (*p_get)(MCExecContext&, MCStringRef&), void (*p_set)(MCExecContext&, MCStringRef), const char *p_other)
	{
		std::string t_begins = text_of(p_get);

		p_set(*m_ctxt, MCSTR(p_other));
		EXPECT_EQ(p_other, text_of(p_get));

		end();
		start();
		EXPECT_EQ(t_begins, text_of(p_get));
	}

	std::string name_of(void (*p_get)(MCExecContext&, MCInterfaceNamedColor&))
	{
		MCInterfaceNamedColor t_color;
		t_color . name = nil;
		p_get(*m_ctxt, t_color);
		std::string t_name = text(t_color . name);
		MCInterfaceNamedColorFree(*m_ctxt, t_color);
		return t_name;
	}

	void begins_with_no_name(void (*p_get)(MCExecContext&, MCInterfaceNamedColor&), void (*p_set)(MCExecContext&, const MCInterfaceNamedColor&))
	{
		EXPECT_EQ("(none)", name_of(p_get));

		MCInterfaceNamedColor t_color;
		t_color . color . red = 0xffff;
		t_color . color . green = t_color . color . blue = 0;
		t_color . name = MCSTR("red");
		p_set(*m_ctxt, t_color);
		EXPECT_EQ("red", name_of(p_get));

		end();
		start();
		EXPECT_EQ("(none)", name_of(p_get));
	}

	// "255,0,0"
	std::string color_of(void (*p_get)(MCExecContext&, MCInterfaceNamedColor&))
	{
		MCInterfaceNamedColor t_color;
		t_color . name = nil;
		p_get(*m_ctxt, t_color);
		std::string t_text = std::to_string(t_color . color . red >> 8) + "," +
		                     std::to_string(t_color . color . green >> 8) + "," +
		                     std::to_string(t_color . color . blue >> 8);
		MCInterfaceNamedColorFree(*m_ctxt, t_color);
		return t_text;
	}

	std::vector<uinteger_t> dashes(void)
	{
		uindex_t t_count = 0;
		uinteger_t *t_dashes = nil;
		MCInterfaceGetDashes(*m_ctxt, t_count, t_dashes);
		std::vector<uinteger_t> t_list(t_dashes, t_dashes + t_count);
		MCMemoryDeleteArray(t_dashes);
		return t_list;
	}

	// "10,20,30,40", its left, top, width and height
	std::string window_bounds(void)
	{
		MCRectangle t_rect;
		MCInterfaceGetWindowBoundingRect(*m_ctxt, t_rect);
		return std::to_string(t_rect . x) + "," + std::to_string(t_rect . y) + "," +
		       std::to_string(t_rect . width) + "," + std::to_string(t_rect . height);
	}

	uinteger_t next_busy_cursor(void)
	{
		uinteger_t t_id = PI_BUSY;
		MCCursorRef t_cursor = nil;
		MCInterfaceSetCursor(*m_ctxt, t_id, false, t_cursor);
		return t_id;
	}

	MCExecContext *m_ctxt = nullptr;
};

} // namespace

// What text written to a file ends its lines with (exec-files.cpp)

TEST_F(settings_at_start, the_textLineEndings)
{
	// 0 is "default", and 3 is "crlf"
	begins_again<intenum_t>(MCFilesGetTextLineEndings, MCFilesSetTextLineEndings, 0, 3);
	EXPECT_EQ(kMCStringLineEndingStyleLegacyNative, MCFilesTextLineEndingStyle());
}

// Those of files, and of the programs that scripts start (exec-files.cpp)

TEST_F(settings_at_start, the_fileType)
{
	EXPECT_EQ("ttxtTEXT", text_of(MCFilesGetFileType));
	begins_again(MCFilesGetFileType, MCFilesSetFileType, "OXTbDATA");
}

TEST_F(settings_at_start, another_type_for_some_files)
{
	{
		MCFilesFileTypeOverride t_type(MCSTR("OXTbSTAK"));
		EXPECT_EQ("OXTbSTAK", text(MCFilesFileSettings() . file_type));
	}
	EXPECT_EQ("ttxtTEXT", text(MCFilesFileSettings() . file_type));

	{
		MCFilesFileTypeOverride t_type(MCSTR("OXTbSTAK"));
		t_type . Restore();
		EXPECT_EQ("ttxtTEXT", text(MCFilesFileSettings() . file_type));

		// (from here on it has nothing left to put back)
		MCFilesSetFileType(*m_ctxt, MCSTR("OXTbDATA"));
	}
	EXPECT_EQ("OXTbDATA", text(MCFilesFileSettings() . file_type));
}

TEST_F(settings_at_start, the_serialControlString)
{
	EXPECT_EQ("baud=9600 parity=N data=8 stop=1", text_of(MCFilesGetSerialControlString));
	begins_again(MCFilesGetSerialControlString, MCFilesSetSerialControlString, "baud=300");
}

TEST_F(settings_at_start, how_programs_are_started)
{
	// (the shellCommand is what the system sets as it starts, which none does here)
	EXPECT_EQ("", text_of(MCFilesGetShellCommand));
	begins_again(MCFilesGetShellCommand, MCFilesSetShellCommand, "/bin/other");
	begins_again(MCFilesGetHideConsoleWindows, MCFilesSetHideConsoleWindows, false);
	begins_again(MCFilesGetCloseEndedProcesses, MCFilesSetCloseEndedProcesses, false);
}

// Whether times are written with AM and PM (exec-datetime.cpp)

TEST_F(settings_at_start, the_twelveHourTime)
{
	begins_again(MCDateTimeGetTwelveTime, MCDateTimeSetTwelveTime, true);
}

// The settings of old stacks (exec-legacy.cpp)

TEST_F(settings_at_start, the_userLevel)
{
	begins_again<uinteger_t>(MCLegacyGetUserLevel, MCLegacySetUserLevel, 8, 3);
}

TEST_F(settings_at_start, the_userModify)
{
	bool t_value = false;
	MCLegacyGetUserModify(*m_ctxt, t_value);
	EXPECT_TRUE(t_value);
	MCLegacySetUserModify(*m_ctxt, false);
	MCLegacyGetUserModify(*m_ctxt, t_value);
	EXPECT_TRUE(t_value);
}

TEST_F(settings_at_start, the_blindTyping)
{
	begins_again(MCLegacyGetBlindTyping, MCLegacySetBlindTyping, true);
}

TEST_F(settings_at_start, the_powerKeys)
{
	begins_again(MCLegacyGetPowerKeys, MCLegacySetPowerKeys, true);
}

TEST_F(settings_at_start, the_longWindowTitles)
{
	begins_again(MCLegacyGetLongWindowTitles, MCLegacySetLongWindowTitles, false);
}

TEST_F(settings_at_start, the_hcImportStat)
{
	begins_again(MCLegacyGetHcImportStat, MCLegacySetHcImportStat, "Loading stack Other...");
}

TEST_F(settings_at_start, the_scriptTextFont)
{
	EXPECT_EQ("", text_of(MCLegacyGetScriptTextFont));
	begins_again(MCLegacyGetScriptTextFont, MCLegacySetScriptTextFont, "Courier");
}

TEST_F(settings_at_start, the_scriptTextSize)
{
	begins_again<uinteger_t>(MCLegacyGetScriptTextSize, MCLegacySetScriptTextSize, 0, 14);
}

TEST_F(settings_at_start, the_soundChannel)
{
	begins_again<uinteger_t>(MCLegacyGetSoundChannel, MCLegacySetSoundChannel, 0, 2);
}

TEST_F(settings_at_start, the_vcPlayer)
{
	begins_again(MCLegacyGetVcPlayer, MCLegacySetVcPlayer, "mplayer");
}

TEST_F(settings_at_start, the_screenVCSharedMemory)
{
	begins_again(MCLegacyGetVcSharedMemory, MCLegacySetVcSharedMemory, false);
}

TEST_F(settings_at_start, the_screenNoPixmaps)
{
	begins_again(MCLegacyGetNoPixmaps, MCLegacySetNoPixmaps, false);
}

TEST_F(settings_at_start, many_shapes_with_one_drag)
{
	begins_again(MCLegacyGetMultiple, MCLegacySetMultiple, false);
	begins_again<uinteger_t>(MCLegacyGetMultiSpace, MCLegacySetMultiSpace, 1, 9);
}

// (the engine goes by these three)
TEST_F(settings_at_start, the_textArrows)
{
	begins_again(MCLegacyGetTextArrows, MCLegacySetTextArrows, true);
	EXPECT_TRUE(MCLegacyUsesTextArrows());
	MCLegacySetTextArrows(*m_ctxt, false);
	EXPECT_FALSE(MCLegacyUsesTextArrows());
}

TEST_F(settings_at_start, the_lowResolutionTimers)
{
	begins_again(MCLegacyGetLowResolutionTimers, MCLegacySetLowResolutionTimers, false);
	EXPECT_FALSE(MCLegacyUsesLowResolutionTimers());
	MCLegacySetLowResolutionTimers(*m_ctxt, true);
	EXPECT_TRUE(MCLegacyUsesLowResolutionTimers());
}

TEST_F(settings_at_start, the_privateColors)
{
	begins_again(MCLegacyGetPrivateColors, MCLegacySetPrivateColors, false);
}

// The settings of the interface (exec-interface2.cpp)

TEST_F(settings_at_start, the_pointerFocus)
{
	begins_again(MCInterfaceGetPointerFocus, MCInterfaceSetPointerFocus, true);
}

TEST_F(settings_at_start, the_dontUseNS)
{
	begins_again(MCInterfaceGetDontUseNavigationServices, MCInterfaceSetDontUseNavigationServices, false);
}

TEST_F(settings_at_start, the_screenSharedMemory)
{
	begins_again(MCInterfaceGetSharedMemory, MCInterfaceSetSharedMemory, false);
}

TEST_F(settings_at_start, the_names_of_the_colors)
{
	begins_with_no_name(MCInterfaceGetPenColor, MCInterfaceSetPenColor);
	begins_with_no_name(MCInterfaceGetBrushColor, MCInterfaceSetBrushColor);
	begins_with_no_name(MCInterfaceGetAccentColor, MCInterfaceSetAccentColor);
	begins_with_no_name(MCInterfaceGetHiliteColor, MCInterfaceSetHiliteColor);
	begins_with_no_name(MCInterfaceGetSelectionHandleColor, MCInterfaceSetSelectionHandleColor);
}

// (The screen says which they are, and that of a computer with a desktop asks the system.
// The one here is that of an engine without windows)
TEST_F(settings_at_start, the_colors_that_the_system_gives)
{
	EXPECT_EQ("0,0,128", color_of(MCInterfaceGetHiliteColor));
	EXPECT_EQ("0,0,128", color_of(MCInterfaceGetAccentColor));
	EXPECT_EQ("0,0,0", color_of(MCInterfaceGetSelectionHandleColor));

	MCInterfaceNamedColor t_color;
	t_color . color . red = 0xffff;
	t_color . color . green = t_color . color . blue = 0;
	t_color . name = nil;
	MCInterfaceSetHiliteColor(*m_ctxt, t_color);
	MCInterfaceSetAccentColor(*m_ctxt, t_color);
	MCInterfaceSetSelectionHandleColor(*m_ctxt, t_color);
	EXPECT_EQ("255,0,0", color_of(MCInterfaceGetHiliteColor));
	EXPECT_EQ("255,0,0", color_of(MCInterfaceGetAccentColor));
	EXPECT_EQ("255,0,0", color_of(MCInterfaceGetSelectionHandleColor));

	end();
	start();
	EXPECT_EQ("0,0,128", color_of(MCInterfaceGetHiliteColor));
	EXPECT_EQ("0,0,128", color_of(MCInterfaceGetAccentColor));
	EXPECT_EQ("0,0,0", color_of(MCInterfaceGetSelectionHandleColor));
}

// (0 is "Motif", which it is where the system has no theme, and 2 is "Windows 95")
TEST_F(settings_at_start, the_lookAndFeel)
{
	begins_again<intenum_t>(MCInterfaceGetLookAndFeel, MCInterfaceSetLookAndFeel, LF_MOTIF, LF_WIN95);
}

// What scripts may not do any more (securemode.cpp). There is no way back from it until
// the engine ends
TEST_F(settings_at_start, the_secureMode)
{
	bool t_value = true;
	MCEngineGetSecureMode(*m_ctxt, t_value);
	EXPECT_FALSE(t_value);
	MCEngineSetSecureMode(*m_ctxt, true);
	MCEngineGetSecureMode(*m_ctxt, t_value);
	EXPECT_TRUE(t_value);
	EXPECT_TRUE(MCSecureModeIsHelper());

	end();
	start();
	MCEngineGetSecureMode(*m_ctxt, t_value);
	EXPECT_FALSE(t_value);
	EXPECT_FALSE(MCSecureModeIsHelper());
}

TEST_F(settings_at_start, the_penColor_and_the_brushColor)
{
	EXPECT_EQ("0,0,0", color_of(MCInterfaceGetPenColor));
	EXPECT_EQ("255,255,255", color_of(MCInterfaceGetBrushColor));

	// What the system's appearance makes of them, as it changes on Windows
	MCColor t_red = {0xFFFF, 0, 0};
	MCColor t_blue = {0, 0, 0xFFFF};
	MCInterfaceChangePaintColors(t_red, t_blue);
	EXPECT_EQ("255,0,0", color_of(MCInterfaceGetPenColor));
	EXPECT_EQ("0,0,255", color_of(MCInterfaceGetBrushColor));

	// Those that the dropper tool picks
	MCInterfacePickPenColor(t_blue);
	EXPECT_EQ("0,0,255", color_of(MCInterfaceGetPenColor));
	EXPECT_EQ("0,0,255", color_of(MCInterfaceGetBrushColor));
	MCInterfacePickBrushColor(t_red);
	EXPECT_EQ("0,0,255", color_of(MCInterfaceGetPenColor));
	EXPECT_EQ("255,0,0", color_of(MCInterfaceGetBrushColor));

	end();
	start();
	EXPECT_EQ("0,0,0", color_of(MCInterfaceGetPenColor));
	EXPECT_EQ("255,255,255", color_of(MCInterfaceGetBrushColor));
}

// "reset paint" makes these as they begin. The rest of what it does, and the
// settings that it makes others of than they begin as, or leaves alone, are in
// tests/lcs/core/interface/paint-tools.livecodescript
TEST_F(settings_at_start, reset_paint_and_the_colors)
{
	MCColor t_red = {0xFFFF, 0, 0};
	MCInterfaceChangePaintColors(t_red, t_red);
	MCInterfaceResetPaintToolSettings();
	EXPECT_EQ("0,0,0", color_of(MCInterfaceGetPenColor));
	EXPECT_EQ("255,255,255", color_of(MCInterfaceGetBrushColor));
}

TEST_F(settings_at_start, the_tools_pictures)
{
	uinteger_t t_id = 0;
	MCInterfaceGetBrush(*m_ctxt, t_id);
	EXPECT_EQ(8u, t_id);
	MCInterfaceGetSpray(*m_ctxt, t_id);
	EXPECT_EQ(34u, t_id);
	MCInterfaceGetEraser(*m_ctxt, t_id);
	EXPECT_EQ(2u, t_id);

	uinteger_t *t_pattern = &t_id;
	MCInterfaceGetPenPattern(*m_ctxt, t_pattern);
	EXPECT_EQ(nullptr, t_pattern);
	t_pattern = &t_id;
	MCInterfaceGetBrushPattern(*m_ctxt, t_pattern);
	EXPECT_EQ(nullptr, t_pattern);
}

TEST_F(settings_at_start, the_busy_cursor)
{
	// It turns: eight pictures, then the first again
	for (uinteger_t i = 0; i < 20; i++)
		EXPECT_EQ(uinteger_t(PI_BUSY1 + i % 8), next_busy_cursor());

	end();
	start();
	EXPECT_EQ(uinteger_t(PI_BUSY1), next_busy_cursor());
	EXPECT_EQ(uinteger_t(PI_BUSY2), next_busy_cursor());
}

TEST_F(settings_at_start, what_the_paint_tools_draw_with)
{
	begins_again(MCInterfaceGetFilled, MCInterfaceSetFilled, false);
	begins_again(MCInterfaceGetCentered, MCInterfaceSetCentered, false);
	begins_again(MCInterfaceGetRoundEnds, MCInterfaceSetRoundEnds, false);
	begins_again(MCInterfaceGetGrid, MCInterfaceSetGrid, true);
	begins_again<uinteger_t>(MCInterfaceGetGridSize, MCInterfaceSetGridSize, 4, 10);
	begins_again<uinteger_t>(MCInterfaceGetLineSize, MCInterfaceSetLineSize, 0, 9);
	begins_again<uinteger_t>(MCInterfaceGetPolySides, MCInterfaceSetPolySides, 4, 7);
	begins_again<uinteger_t>(MCInterfaceGetSlices, MCInterfaceSetSlices, 16, 8);
	begins_again<uinteger_t>(MCInterfaceGetStartAngle, MCInterfaceSetStartAngle, 0, 45);
	begins_again<uinteger_t>(MCInterfaceGetArcAngle, MCInterfaceSetArcAngle, 360, 90);
	begins_again<uinteger_t>(MCInterfaceGetRoundRadius, MCInterfaceSetRoundRadius, 15, 40);
}

TEST_F(settings_at_start, the_dashes)
{
	EXPECT_EQ(std::vector<uinteger_t>(), dashes());

	uinteger_t t_dashes[] = {4, 2, 255};
	MCInterfaceSetDashes(*m_ctxt, 3, t_dashes);
	EXPECT_EQ(std::vector<uinteger_t>(t_dashes, t_dashes + 3), dashes());

	end();
	start();
	EXPECT_EQ(std::vector<uinteger_t>(), dashes());
}

TEST_F(settings_at_start, how_fast_things_go)
{
	begins_again<uinteger_t>(MCInterfaceGetRepeatRate, MCInterfaceSetRepeatRate, 50, 5);
	begins_again<uinteger_t>(MCInterfaceGetRepeatDelay, MCInterfaceSetRepeatDelay, 250, 5);
	begins_again<uinteger_t>(MCInterfaceGetTypeRate, MCInterfaceSetTypeRate, 100, 5);
	begins_again<uinteger_t>(MCInterfaceGetSyncRate, MCInterfaceSetSyncRate, 20, 5);
	begins_again<uinteger_t>(MCInterfaceGetEffectRate, MCInterfaceSetEffectRate, 2000, 5);
	begins_again<uinteger_t>(MCInterfaceGetMoveSpeed, MCInterfaceSetMoveSpeed, 200, 5);
	begins_again<uinteger_t>(MCInterfaceGetTooltipDelay, MCInterfaceSetTooltipDelay, 500, 5);
	begins_again<uinteger_t>(MCInterfaceGetBlinkRate, MCInterfaceSetBlinkRate, 600, 5);
	begins_again<uinteger_t>(MCInterfaceGetDragSpeed, MCInterfaceSetDragSpeed, 0, 5);
}

TEST_F(settings_at_start, how_often_idle_is_sent)
{
	begins_again<uinteger_t>(MCInterfaceGetIdleRate, MCInterfaceSetIdleRate, 200, 50);
	// (a tick is a sixtieth of a second)
	begins_again<uinteger_t>(MCInterfaceGetIdleTicks, MCInterfaceSetIdleTicks, 12, 3);

	// A script cannot ask for no time at all between two, and an external can
	MCInterfaceSetIdleRate(*m_ctxt, 0);
	EXPECT_EQ(1, MCInterfaceRateSettings() . idle_rate);
	MCInterfaceSetIdleTicks(*m_ctxt, 0);
	EXPECT_EQ(1, MCInterfaceRateSettings() . idle_rate);
	MCInterfaceChangeIdleRate(0);
	EXPECT_EQ(0, MCInterfaceRateSettings() . idle_rate);
}

TEST_F(settings_at_start, what_a_double_click_and_a_drag_are)
{
	begins_again<uinteger_t>(MCInterfaceGetDoubleTime, MCInterfaceSetDoubleTime, 250, 5);
	begins_again<uinteger_t>(MCInterfaceGetDoubleDelta, MCInterfaceSetDoubleDelta, 4, 5);
	begins_again<uinteger_t>(MCInterfaceGetDragDelta, MCInterfaceSetDragDelta, 4, 5);
}

TEST_F(settings_at_start, which_windows_are_in_front_and_how_they_look)
{
	begins_again(MCInterfaceGetRaiseMenus, MCInterfaceSetRaiseMenus, true);
	begins_again(MCInterfaceGetRaisePalettes, MCInterfaceSetRaisePalettes, true);
	begins_again(MCInterfaceGetActivatePalettes, MCInterfaceSetActivatePalettes, true);
#ifdef _MACOSX
	begins_again(MCInterfaceGetHidePalettes, MCInterfaceSetHidePalettes, true);
#else
	begins_again(MCInterfaceGetHidePalettes, MCInterfaceSetHidePalettes, false);
#endif
	begins_again(MCInterfaceGetRaiseWindows, MCInterfaceSetRaiseWindows, false);
	begins_again(MCInterfaceGetHideBackdrop, MCInterfaceSetHideBackdrop, false);
	begins_again(MCInterfaceGetUseSystemWindowColor, MCInterfaceSetUseSystemWindowColor, false);
	begins_again(MCInterfaceGetUseDesktopAppearance, MCInterfaceSetUseDesktopAppearance, false);
}

// The system's dialogs are used where the screen has them, which that of an
// engine without windows has not
TEST_F(settings_at_start, whose_dialogs_are_used)
{
	begins_again(MCInterfaceGetSystemFileSelector, MCInterfaceSetSystemFileSelector, false);
	begins_again(MCInterfaceGetSystemColorSelector, MCInterfaceSetSystemColorSelector, false);
	begins_again(MCInterfaceGetSystemPrintSelector, MCInterfaceSetSystemPrintSelector, false);
}

TEST_F(settings_at_start, what_the_keys_and_the_pointer_tool_do)
{
	begins_again(MCInterfaceGetEmacsKeyBindings, MCInterfaceSetEmacsKeyBindings, false);
	begins_again(MCInterfaceGetNavigationArrows, MCInterfaceSetNavigationArrows, true);
	begins_again(MCInterfaceGetAllowInlineInput, MCInterfaceSetAllowInlineInput, true);
	begins_again(MCInterfaceGetModifierRawKeys, MCInterfaceSetModifierRawKeys, false);
	begins_again<uinteger_t>(MCInterfaceGetExtendKey, MCInterfaceSetExtendKey, 5, 3);
	begins_again(MCInterfaceGetSelectGroupedControls, MCInterfaceSetSelectGroupedControls, false);
	begins_again(MCInterfaceGetRelayerGroupedControls, MCInterfaceSetRelayerGroupedControls, false);
	// 1 is "intersect", and 0 is "surround"
	begins_again<intenum_t>(MCInterfaceGetSelectionMode, MCInterfaceSetSelectionMode, 1, 0);
	begins_again(MCInterfaceGetProportionalThumbs, MCInterfaceSetProportionalThumbs, true);
	begins_again(MCInterfaceGetShowInvisibles, MCInterfaceSetShowInvisibles, false);

	// (setting it needs a stack)
	uinteger_t t_cursor = 1;
	MCInterfaceGetDefaultCursor(*m_ctxt, t_cursor);
	EXPECT_EQ(0u, t_cursor);
}

TEST_F(settings_at_start, how_scripts_are_read)
{
	begins_again(MCEngineGetExplicitVariables, MCEngineSetExplicitVariables, false);
	begins_again(MCEngineGetPreserveVariables, MCEngineSetPreserveVariables, false);

	// (what "do" sets and gives back is the same setting)
	MCEngineChangeExplicitVariables(true);
	bool t_value = false;
	MCEngineGetExplicitVariables(*m_ctxt, t_value);
	EXPECT_TRUE(t_value);
	EXPECT_TRUE(MCEngineScriptSettings() . explicit_variables);
	MCEngineChangeExplicitVariables(false);
}

TEST_F(settings_at_start, what_stops_a_script)
{
	begins_again(MCEngineGetAllowInterrupts, MCEngineSetAllowInterrupts, true);

	// The keys that stop a script, where they may not
	MCEngineSetAllowInterrupts(*m_ctxt, false);
	bool t_interrupt = true;
	MCEngineEvalInterrupt(*m_ctxt, t_interrupt);
	EXPECT_FALSE(t_interrupt);
	EXPECT_FALSE(MCEngineInterruptScript());
	MCEngineEvalInterrupt(*m_ctxt, t_interrupt);
	EXPECT_TRUE(t_interrupt);

	// A script that is stopped, whatever the settings are
	EXPECT_FALSE(MCEngineAreScriptsAborted());
	MCEngineAbortScripts();
	EXPECT_TRUE(MCEngineAreScriptsAborted());

	end();
	start();
	EXPECT_FALSE(MCEngineIsInterrupted());
	EXPECT_FALSE(MCEngineAreScriptsAborted());

	// The end of an abort, which the engine's loop calls
	MCEngineAbortScripts();
	MCEngineEndAbort();
	EXPECT_FALSE(MCEngineAreScriptsAborted());
}

TEST_F(settings_at_start, the_end_of_the_engine)
{
	EXPECT_FALSE(MCEngineIsQuitting());
	EXPECT_EQ(0, MCEngineGetExitStatus());

	MCEngineSetExitStatus(5);
	EXPECT_FALSE(MCEngineIsQuitting());

	// (The handlers that run go on)
	MCEngineQuit();
	EXPECT_TRUE(MCEngineIsQuitting());
	EXPECT_FALSE(MCexitall);

	MCEngineCancelQuit();
	EXPECT_FALSE(MCEngineIsQuitting());
	EXPECT_EQ(5, MCEngineGetExitStatus());

	MCEngineQuitAndExitHandlers();
	EXPECT_TRUE(MCEngineIsQuitting());
	EXPECT_TRUE(MCexitall);

	end();
	start();
	EXPECT_FALSE(MCEngineIsQuitting());
	EXPECT_EQ(0, MCEngineGetExitStatus());
}

TEST_F(settings_at_start, the_dialogData)
{
	// Nothing, which is not the same as empty
	MCAutoValueRef t_value;
	MCInterfaceGetDialogData(*m_ctxt, &t_value);
	EXPECT_EQ(static_cast<MCValueRef>(kMCNull), *t_value);

	MCInterfaceSetDialogData(*m_ctxt, MCSTR("OK"));
	t_value . Reset();
	MCInterfaceGetDialogData(*m_ctxt, &t_value);
	EXPECT_TRUE(MCValueIsEqualTo(MCSTR("OK"), *t_value));

	end();
	start();
	t_value . Reset();
	MCInterfaceGetDialogData(*m_ctxt, &t_value);
	EXPECT_EQ(static_cast<MCValueRef>(kMCNull), *t_value);
}

// (show groups and hide groups draw the open stacks anew, which needs a screen)
TEST_F(settings_at_start, how_links_look)
{
	EXPECT_EQ("0,0,239", color_of(MCInterfaceGetLinkColor));
	EXPECT_EQ("255,0,0", color_of(MCInterfaceGetLinkHiliteColor));
	EXPECT_EQ("81,24,128", color_of(MCInterfaceGetLinkVisitedColor));
	begins_with_no_name(MCInterfaceGetLinkColor, MCInterfaceSetLinkColor);
	begins_with_no_name(MCInterfaceGetLinkHiliteColor, MCInterfaceSetLinkHiliteColor);
	begins_with_no_name(MCInterfaceGetLinkVisitedColor, MCInterfaceSetLinkVisitedColor);
	begins_again(MCInterfaceGetUnderlineLinks, MCInterfaceSetUnderlineLinks, true);

	// (an engine that ends lets go of the names, and leaves the links as they begin)
	MCInterfaceNamedColor t_color;
	t_color . color . red = t_color . color . green = t_color . color . blue = 0;
	t_color . name = MCSTR("black");
	MCInterfaceSetLinkColor(*m_ctxt, t_color);
	EXPECT_EQ("0,0,0", color_of(MCInterfaceGetLinkColor));
	MCInterfaceFinalize(*m_ctxt);
	EXPECT_EQ("(none)", name_of(MCInterfaceGetLinkColor));
	EXPECT_EQ("0,0,239", color_of(MCInterfaceGetLinkColor));
}

// (The screen of a computer with a desktop says how large it is when it opens)
TEST_F(settings_at_start, where_stacks_open)
{
	EXPECT_EQ("0,0,0,0", window_bounds());

	MCRectangle t_rect;
	MCU_set_rect(t_rect, 10, 20, 30, 40);
	MCInterfaceSetWindowBoundingRect(*m_ctxt, t_rect);
	EXPECT_EQ("10,20,30,40", window_bounds());

	end();
	start();
	EXPECT_EQ("0,0,0,0", window_bounds());
}

TEST_F(settings_at_start, the_bufferHiddenImages)
{
	begins_again(MCInterfaceGetBufferImages, MCInterfaceSetBufferImages, false);
}

// That of a text or of a cursor is opened though it is hidden, whatever a script set
TEST_F(settings_at_start, hidden_images_that_are_seen_elsewhere)
{
	for (bool t_setting : {false, true})
	{
		MCInterfaceSetBufferImages(*m_ctxt, t_setting);
		{
			MCHiddenImagesAreOpened t_text;
			EXPECT_TRUE(MCInterfaceControlSettings() . buffer_hidden_images);
			{
				MCHiddenImagesAreOpened t_cursor;
				EXPECT_TRUE(MCInterfaceControlSettings() . buffer_hidden_images);
			}
			EXPECT_TRUE(MCInterfaceControlSettings() . buffer_hidden_images);
		}
		EXPECT_EQ(t_setting, MCInterfaceControlSettings() . buffer_hidden_images);
	}
}

// How often the screen is locked (redraw.cpp)
TEST_F(settings_at_start, the_locks_of_the_screen)
{
	EXPECT_FALSE(MCRedrawIsScreenLocked());
	MCRedrawLockScreen();
	MCRedrawLockScreen();
	EXPECT_TRUE(MCRedrawIsScreenLocked());

	uint2 t_locks = 0;
	MCRedrawSaveLockScreen(t_locks);
	EXPECT_EQ(2, t_locks);

	end();
	start();
	EXPECT_FALSE(MCRedrawIsScreenLocked());

	// (what a handler does when it ends, to the locks of what called it)
	MCRedrawRestoreLockScreen(t_locks);
	EXPECT_TRUE(MCRedrawIsScreenLocked());
}

// How many waits go on (uidc.cpp)
TEST_F(settings_at_start, the_waitDepth)
{
	EXPECT_EQ(0, MCscreen -> getwaitdepth());
}

TEST_F(settings_at_start, the_underline_of_HyperCards_grouped_text)
{
	EXPECT_FALSE(MCInterfaceControlSettings() . underline_hypertalk_groups);
	MCInterfaceChangeUnderlineHyperTalkGroups(true);
	EXPECT_TRUE(MCInterfaceControlSettings() . underline_hypertalk_groups);

	end();
	start();
	EXPECT_FALSE(MCInterfaceControlSettings() . underline_hypertalk_groups);
}

TEST_F(settings_at_start, what_pictures_and_stacks_are_saved_as)
{
	begins_again<double>(MCInterfaceGetScreenGamma, MCInterfaceSetScreenGamma, 2.2, 1.5);
	begins_again<uinteger_t>(MCInterfaceGetJpegQuality, MCInterfaceSetJpegQuality, 100, 50);
	begins_again<intenum_t>(MCInterfaceGetPaintCompression, MCInterfaceSetPaintCompression, EX_PBM, EX_PNG);

	MCInterfaceStackFileVersion t_version;
	MCInterfaceGetStackFileVersion(*m_ctxt, t_version);
	EXPECT_EQ(uint4(kMCStackFileFormatCurrentVersion), t_version . version);
	t_version . version = kMCStackFileFormatVersion_5_5;
	MCInterfaceSetStackFileVersion(*m_ctxt, t_version);
	MCInterfaceGetStackFileVersion(*m_ctxt, t_version);
	EXPECT_EQ(uint4(kMCStackFileFormatVersion_5_5), t_version . version);

	end();
	start();
	MCInterfaceGetStackFileVersion(*m_ctxt, t_version);
	EXPECT_EQ(uint4(kMCStackFileFormatCurrentVersion), t_version . version);
}

TEST_F(settings_at_start, the_stackFileType)
{
	EXPECT_EQ("RevoRSTK", text_of(MCInterfaceGetStackFileType));
	begins_again(MCInterfaceGetStackFileType, MCInterfaceSetStackFileType, "OXTbSTAK");

	// That of an engine whose own name begins with "rev" is MetaCard's
	end();
	start("/folder/revolution");
	EXPECT_EQ("MCRDMSTK", text_of(MCInterfaceGetStackFileType));
	end();
	start("revolution");
	EXPECT_EQ("MCRDMSTK", text_of(MCInterfaceGetStackFileType));
	end();
	start("/revolution/engine");
	EXPECT_EQ("RevoRSTK", text_of(MCInterfaceGetStackFileType));
}

// Those of recordings, players and QuickTime's effects (exec-multimedia.cpp)

TEST_F(settings_at_start, what_a_recording_has)
{
	begins_again<uinteger_t>(MCMultimediaGetRecordSampleSize, MCMultimediaSetRecordSampleSize, 8, 16);
	begins_again<uinteger_t>(MCMultimediaGetRecordChannels, MCMultimediaSetRecordChannels, 1, 2);
	begins_again<double>(MCMultimediaGetRecordRate, MCMultimediaSetRecordRate, 22.05, 44.1);
}

TEST_F(settings_at_start, the_dontUseQT)
{
	begins_again(MCMultimediaGetDontUseQt, MCMultimediaSetDontUseQt, true);
}

TEST_F(settings_at_start, the_dontUseQTEffects)
{
	begins_again(MCMultimediaGetDontUseQtEffects, MCMultimediaSetDontUseQtEffects, true);
}

TEST_F(settings_at_start, the_qtIdleRate)
{
	begins_again<uinteger_t>(MCMultimediaGetQtIdleRate, MCMultimediaSetQtIdleRate, 50, 20);
}

TEST_F(settings_at_start, the_recordCompression)
{
	EXPECT_EQ("raw ", text_of(MCMultimediaGetRecordCompression));
	begins_again(MCMultimediaGetRecordCompression, MCMultimediaSetRecordCompression, "ulaw");
}

TEST_F(settings_at_start, the_recordInput)
{
	EXPECT_EQ("dflt", text_of(MCMultimediaGetRecordInput));
	begins_again(MCMultimediaGetRecordInput, MCMultimediaSetRecordInput, "imic");
}

// Those of sockets and URLs (exec-network.cpp), and of the certificates that a
// secure one trusts (exec-security.cpp)

TEST_F(settings_at_start, how_sockets_are_opened)
{
	begins_again<double>(MCNetworkGetSocketTimeout, MCNetworkSetSocketTimeout, 10000, 500);
	begins_again(MCNetworkGetAllowDatagramBroadcasts, MCNetworkSetAllowDatagramBroadcasts, false);

	EXPECT_EQ("", text_of(MCNetworkGetDefaultNetworkInterface));
	begins_again(MCNetworkGetDefaultNetworkInterface, MCNetworkSetDefaultNetworkInterface, "127.0.0.1");

	EXPECT_EQ("", text_of(MCSecurityGetSslCertificates));
	begins_again(MCSecurityGetSslCertificates, MCSecuritySetSslCertificates, "/folder/one.pem");
}

// (X_open and X_close make it and let it go)
TEST_F(settings_at_start, what_the_last_URL_gave)
{
	MCUrlResultInitialize();
	EXPECT_TRUE(MCValueIsEmpty(MCUrlResultGet()));

	EXPECT_TRUE(MCUrlResultSet(MCSTR("first")));
	MCUrlResultAppend(MCSTR(" and "));
	MCUrlResultAppend(MCSTR("second"));
	MCAutoValueRef t_copy;
	EXPECT_TRUE(MCUrlResultCopy(&t_copy));
	EXPECT_TRUE(MCValueIsEqualTo(MCSTR("first and second"), *t_copy));

	MCUrlResultClear();
	EXPECT_TRUE(MCValueIsEmpty(MCUrlResultGet()));
	EXPECT_TRUE(MCValueIsEqualTo(MCSTR("first and second"), *t_copy));

	EXPECT_TRUE(MCUrlResultSet(MCSTR("left over")));
	MCUrlResultFinalize();
	MCUrlResultInitialize();
	EXPECT_TRUE(MCValueIsEmpty(MCUrlResultGet()));
	MCUrlResultFinalize();
}

TEST_F(settings_at_start, the_httpHeaders)
{
	EXPECT_EQ("", text_of(MCNetworkGetHttpHeaders));
	begins_again(MCNetworkGetHttpHeaders, MCNetworkSetHttpHeaders, "Accept: text/plain");
}

TEST_F(settings_at_start, the_httpProxy)
{
	EXPECT_EQ("", text_of(MCNetworkGetHttpProxy));
	begins_again(MCNetworkGetHttpProxy, MCNetworkSetHttpProxy, "proxy.example.com:8080");
}

TEST_F(settings_at_start, the_ftpProxy)
{
	EXPECT_EQ("", text_of(MCNetworkGetFtpProxy));
	begins_again(MCNetworkGetFtpProxy, MCNetworkSetFtpProxy, "proxy.example.com:8080");
}
