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
   Seth Morrow (2026) and Emily-Elizabeth Howard (2026); its Git history and
   CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "mcio.h"
#include "sysdefs.h"

#include "uncaughterror.h"
#include "globals.h"
#include "startup.h"
#include "inputstate.h"
#include "menustate.h"
#include "toolstate.h"
#include "templateobjects.h"
#include "dragdrop.h"
#include "cursors.h"
#include "field.h"
#include "stack.h"
#include "card.h"
#include "button.h"
#include "util.h"
#include "dispatch.h"
#include "stacklst.h"
#include "image.h"
#include "sellst.h"
#include "chunk.h"
#include "date.h"

#include "exec.h"
#include "mode.h"

#include "eps.h"
#include "graphic.h"
#include "group.h"
#include "scrolbar.h"
#include "player.h"
#include "aclip.h"
#include "vclip.h"
#include "osspec.h"
#include "variable.h"

#include "card.h"
#include "cardlst.h"

#include "undolst.h"

#include "redraw.h"
#include "visual.h"
#include "mctheme.h"

#include "objptr.h"

#include "stackfileformat.h"

#include "exec-interface.h"
#include "interface-settings.h"
#include "resolution.h"

#include "scriptpt.h"

////////////////////////////////////////////////////////////////////////////////

void MCInterfaceNamedColorParse(MCExecContext& ctxt, MCStringRef p_input, MCInterfaceNamedColor& r_output)
{
	if (MCStringIsEmpty(p_input))
	{
		r_output . name = MCValueRetain(kMCEmptyString);
		return;
	}

	MCColor t_color;
	MCStringRef t_color_name;
	t_color_name = nil;
	if (!MCscreen -> parsecolor(p_input, t_color, &t_color_name))
	{
		 ctxt . LegacyThrow(EE_PROPERTY_BADCOLOR);
		 return;
	}
	
	r_output . color = t_color;
	r_output . name = t_color_name;
}

void MCInterfaceNamedColorFormat(MCExecContext& ctxt, const MCInterfaceNamedColor& p_input, MCStringRef& r_output)
{
	if (p_input . name != nil)
	{
		r_output = (MCStringRef)MCValueRetain(p_input . name);
		return;
	}
	
	if (ctxt . FormatLegacyColor(p_input . color, r_output))
		return;
		
	ctxt . Throw();
}

void MCInterfaceNamedColorInit(MCExecContext& ctxt, MCInterfaceNamedColor& r_output)
{
	MCMemoryClear(&r_output, sizeof(MCInterfaceNamedColor));
}

void MCInterfaceNamedColorFree(MCExecContext& ctxt, MCInterfaceNamedColor& p_input)
{
    if (p_input . name != nil)
        MCValueRelease(p_input . name);
}

void MCInterfaceNamedColorCopy(MCExecContext& ctxt, const MCInterfaceNamedColor& p_source, MCInterfaceNamedColor& r_target)
{
	r_target . color = p_source . color;
	if (p_source . name != nil)
		r_target . name = (MCStringRef)MCValueRetain(p_source . name);
    else
        r_target . name = nil;
}

bool MCInterfaceNamedColorIsEqualTo(const MCInterfaceNamedColor& p_left, const MCInterfaceNamedColor& p_right)
{
	if (p_left . name != nil && p_right . name != nil)
		return MCStringIsEqualTo(p_left . name, p_right . name, kMCStringOptionCompareCaseless);

	if (p_left . name != nil || p_right . name != nil)
		return false;

	return p_left . color . red == p_right . color . red &&
			p_left . color . green == p_right . color . green &&
			p_left . color . blue == p_right . color . blue;
}

static MCExecCustomTypeInfo _kMCInterfaceNamedColorTypeInfo =
{
	"Interface.NamedColor",
	sizeof(MCInterfaceNamedColor),
	(void *)MCInterfaceNamedColorParse,
	(void *)MCInterfaceNamedColorFormat,
	(void *)MCInterfaceNamedColorFree
};

//////////

enum MCInterfaceBackdropType
{
	kMCInterfaceBackdropTypeNone,
	kMCInterfaceBackdropTypeColor,
	kMCInterfaceBackdropTypePattern,
};

struct MCInterfaceBackdrop
{
	MCInterfaceBackdropType type;
	union
	{
		MCInterfaceNamedColor named_color;
		uinteger_t pattern;
	};
};

static void MCInterfaceBackdropParse(MCExecContext& ctxt, MCStringRef p_input, MCInterfaceBackdrop& r_backdrop)
{
	if (MCValueIsEmpty(p_input) ||
		MCStringIsEqualToCString(p_input, "none", kMCCompareCaseless))
	{
		r_backdrop . type = kMCInterfaceBackdropTypeNone;
		return;
	}

	bool t_converted;
	if (!ctxt . TryToConvertToUnsignedInteger(p_input, t_converted, r_backdrop . pattern))
	{
		ctxt . Throw();
		return;
	}

	if (t_converted)
	{
		if (r_backdrop . pattern == 0)
			r_backdrop . type = kMCInterfaceBackdropTypeNone;
		else
        {
			r_backdrop . type = kMCInterfaceBackdropTypePattern;
            
            if (r_backdrop . pattern <= PI_END - PI_PATTERNS)
                r_backdrop . pattern += PI_PATTERNS;
        }

		return;
	}

	MCInterfaceNamedColorParse(ctxt, p_input, r_backdrop . named_color);
	if (ctxt . HasError())
	{
		// Should EE_BACKDROP_BADVALUE (?)
		return;
	}

	r_backdrop . type = kMCInterfaceBackdropTypeColor;
}

static void MCInterfaceBackdropFormat(MCExecContext& ctxt, const MCInterfaceBackdrop& p_backdrop, MCStringRef& r_output)
{
	switch(p_backdrop . type)
	{
	case kMCInterfaceBackdropTypeNone:
		if (MCStringCreateWithCString("none", r_output))
			return;
		break;
	case kMCInterfaceBackdropTypeColor:
		MCInterfaceNamedColorFormat(ctxt, p_backdrop . named_color, r_output);
		return;
	case kMCInterfaceBackdropTypePattern:
        uinteger_t t_backdrop;
        t_backdrop = p_backdrop . pattern;
        
        if (t_backdrop <= PI_END && t_backdrop >= PI_PATTERNS)
            t_backdrop -= PI_PATTERNS;
        
		if (ctxt . FormatUnsignedInteger(t_backdrop, r_output))
			return;
		break;
	}

	ctxt . Throw();
}

static void MCInterfaceBackdropInit(MCExecContext& ctxt, MCInterfaceBackdrop& r_backdrop)
{
	MCMemoryClear(&r_backdrop, sizeof(MCInterfaceBackdrop));
}

static void MCInterfaceBackdropFree(MCExecContext& ctxt, MCInterfaceBackdrop& p_backdrop)
{
	if (p_backdrop . type == kMCInterfaceBackdropTypeColor)
		MCInterfaceNamedColorFree(ctxt, p_backdrop . named_color);
}

static void MCInterfaceBackdropCopy(MCExecContext& ctxt, const MCInterfaceBackdrop& p_source, MCInterfaceBackdrop& r_target)
{
	r_target . type = p_source . type;
	if (r_target . type == kMCInterfaceBackdropTypePattern)
		r_target . pattern = p_source . pattern;
	else if (r_target . type == kMCInterfaceBackdropTypeColor)
		MCInterfaceNamedColorCopy(ctxt, p_source . named_color, r_target . named_color);
}

static bool MCInterfaceBackdropIsEqualTo(const MCInterfaceBackdrop& p_left, const MCInterfaceBackdrop& p_right)
{
	if (p_left . type != p_right . type)
		return false;

	if (p_left . type == kMCInterfaceBackdropTypeNone)
		return true;

	if (p_left . type == kMCInterfaceBackdropTypePattern)
		return p_left . pattern == p_right . pattern;

	return MCInterfaceNamedColorIsEqualTo(p_left . named_color, p_right . named_color);
}

static MCExecCustomTypeInfo _kMCInterfaceBackdropTypeInfo =
{
	"Interface.Backdrop",
	sizeof(MCInterfaceBackdrop),
	(void *)MCInterfaceBackdropParse,
	(void *)MCInterfaceBackdropFormat,
	(void *)MCInterfaceBackdropFree,
};

//////////

void MCInterfaceStackFileVersionParse(MCExecContext& ctxt, MCStringRef p_input, MCInterfaceStackFileVersion& r_version)
{
	uint4 major = 0, minor = 0, revision = 0, version = 0;
	uint4 count;
	// MW-2006-03-24: This should be snscanf - except it doesn't exist on BSD!!
	char *t_version;
	/* UNCHECKED */ MCStringConvertToCString(p_input, t_version);
    count = sscanf(t_version, "%d.%d.%d", &major, &minor, &revision);
    MCMemoryDeleteArray(t_version);
	
	version = major * 1000 + minor * 100 + revision * 10;
	
	// MW-2012-03-04: [[ StackFile5500 ]] Allow versions up to 5500 to be set.
	// MW-2013-12-05: [[ UnicodeFileFormat ]] Allow versions up to 7000 to be set.
    // MW-2014-12-17: [[ Widgets ]] Allow versions up to 8000 to be set.
	if (count < 2 || version < kMCStackFileFormatMinimumExportVersion || version > kMCStackFileFormatCurrentVersion)
	{
		ctxt . LegacyThrow(EE_PROPERTY_STACKFILEBADVERSION);
		return;
	}
    
    r_version . version = version;
}

void MCInterfaceStackFileVersionFormat(MCExecContext& ctxt, const MCInterfaceStackFileVersion& p_version, MCStringRef& r_output)
{
	if (p_version . version % 100 == 0)
	{
		if (MCStringFormat(r_output, "%d.%d", p_version . version / 1000, (p_version . version % 1000) / 100))
			return;
	}
	else
	{
		if (MCStringFormat(r_output, "%d.%d.%d", p_version . version / 1000, (p_version . version % 1000) / 100, (p_version . version % 100) / 10))
			return;
	}
    
	ctxt . Throw();
}

void MCInterfaceStackFileVersionFree(MCExecContext& ctxt, MCInterfaceStackFileVersion& p_version)
{

}

static MCExecCustomTypeInfo _kMCInterfaceStackFileVersionTypeInfo =
{
	"Interface.StackFileVersion",
	sizeof(MCInterfaceStackFileVersion),
	(void *)MCInterfaceStackFileVersionParse,
	(void *)MCInterfaceStackFileVersionFormat,
	(void *)MCInterfaceStackFileVersionFree,
};

//////////

void MCInterfaceTabStopsParse(MCExecContext& ctxt, bool p_is_relative, uinteger_t* p_tabs, uindex_t p_tab_count, uint2*& r_new_stops, uindex_t& r_new_stop_count)
{
    MCAutoArray<uint2> t_new_tabs;
    
    uint2 t_previous_tab_stop;
    t_previous_tab_stop = 0;
    
    for (uindex_t i = 0; i < p_tab_count; i++)
    {
        if (p_tabs[i] > 65535)
        {
            ctxt . LegacyThrow(EE_PROPERTY_NAN);
            return;
        }
        
        // AL-2014-06-25: [[ Bug 12697 ]] If a tabStop is smaller than the preceding one,
        //  then calculate as relative distance.
        if (p_is_relative || p_tabs[i] < t_previous_tab_stop)
        {
            t_new_tabs . Push(p_tabs[i] + t_previous_tab_stop);
            t_previous_tab_stop = t_new_tabs[i];
        }
        else
        {
            t_new_tabs . Push(p_tabs[i]);
            // AL-2014-09-10: [[ Bug 13375 ]] Only reset the previous tab stop if this 
            //  non-relative tab stop was successfully placed at the specified location
            t_previous_tab_stop = p_tabs[i];
        }
    }
    
    t_new_tabs . Take(r_new_stops, r_new_stop_count);
}

//////////

static MCExecEnumTypeElementInfo _kMCInterfaceLookAndFeelElementInfo[] =
{	
	{ "Appearance Manager", LF_AM, false },
	{ "Motif", LF_MOTIF, false },
	{ "Macintosh", LF_MAC, false },
	{ "Windows 95", LF_WIN95, false },
};

static MCExecEnumTypeInfo _kMCInterfaceLookAndFeelTypeInfo =
{
	"Interface.LookAndFeel",
	sizeof(_kMCInterfaceLookAndFeelElementInfo) / sizeof(MCExecEnumTypeElementInfo),
	_kMCInterfaceLookAndFeelElementInfo
};

//////////

static MCExecEnumTypeElementInfo _kMCInterfacePaintCompressionElementInfo[] =
{
	{ "png", EX_PNG, false },
	{ "jpeg", EX_JPEG, false },
	{ "gif", EX_GIF, false },
	{ "rle", EX_PBM, false },
	// OXT-Beyond: changed images hold their pixels uncompressed until their
	//   data is needed (MCImage::setbitmap). EX_RAW, the export format of
	//   plain pixels, is what nothing else sets this property to.
	{ "none", EX_RAW, false },
};

static MCExecEnumTypeInfo _kMCInterfacePaintCompressionTypeInfo =
{
	"Interface.PaintCompression",
	sizeof(_kMCInterfacePaintCompressionElementInfo) / sizeof(MCExecEnumTypeElementInfo),
	_kMCInterfacePaintCompressionElementInfo,
};

//////////

static MCExecEnumTypeElementInfo _kMCInterfaceProcessTypeElementInfo[] =
{
	{ "background", 0, false },
	{ "foreground", 1, false },
};

static MCExecEnumTypeInfo _kMCInterfaceProcessTypeTypeInfo =
{
	"Interface.ProcessType",
	sizeof(_kMCInterfaceProcessTypeElementInfo) / sizeof(MCExecEnumTypeElementInfo),
	_kMCInterfaceProcessTypeElementInfo,
};

//////////

static MCExecEnumTypeElementInfo _kMCInterfaceSelectionModeElementInfo[] =
{
	{ "surround", 0, false },
	{ "intersect", 1, false },
};

static MCExecEnumTypeInfo _kMCInterfaceSelectionModeTypeInfo =
{
	"Interface.ProcessType",
	sizeof(_kMCInterfaceSelectionModeElementInfo) / sizeof(MCExecEnumTypeElementInfo),
	_kMCInterfaceSelectionModeElementInfo,
};

//////////

static MCExecEnumTypeElementInfo _kMCInterfaceSystemAppearanceElementInfo[] =
{
	{ "light", 0, false },
	{ "dark", 1, false },
};

static MCExecEnumTypeInfo _kMCInterfaceSystemAppearanceTypeInfo =
{
	"Interface.ProcessType",
	sizeof(_kMCInterfaceSystemAppearanceElementInfo) / sizeof(MCExecEnumTypeElementInfo),
	_kMCInterfaceSystemAppearanceElementInfo,
};

////////////////////////////////////////////////////////////////////////////////

MCExecEnumTypeInfo *kMCInterfaceLookAndFeelTypeInfo = &_kMCInterfaceLookAndFeelTypeInfo;
MCExecCustomTypeInfo *kMCInterfaceBackdropTypeInfo = &_kMCInterfaceBackdropTypeInfo;
MCExecCustomTypeInfo *kMCInterfaceNamedColorTypeInfo = &_kMCInterfaceNamedColorTypeInfo;
MCExecEnumTypeInfo *kMCInterfacePaintCompressionTypeInfo = &_kMCInterfacePaintCompressionTypeInfo;
MCExecEnumTypeInfo *kMCInterfaceProcessTypeTypeInfo = &_kMCInterfaceProcessTypeTypeInfo;
MCExecEnumTypeInfo *kMCInterfaceSelectionModeTypeInfo = &_kMCInterfaceSelectionModeTypeInfo;
MCExecCustomTypeInfo *kMCInterfaceStackFileVersionTypeInfo = &_kMCInterfaceStackFileVersionTypeInfo;
MCExecEnumTypeInfo *kMCInterfaceSystemAppearanceTypeInfo = &_kMCInterfaceSystemAppearanceTypeInfo;

////////////////////////////////////////////////////////////////////////////////

static MCInterfaceBackdrop MCbackdrop;
static MCPatternRef MCbackdroppattern;
static uint4 MCiconid;
static MCStringRef MCiconmenu;
static uint4 MCstatusiconid;
static MCStringRef MCstatusiconmenu;
static MCStringRef MCstatusicontooltip;

// OXT-Beyond: what the properties below keep, and nothing outside this file
// reads. As with the variables above, MCInterfaceInitialize makes them as the
// engine starts, MCInterfaceFinalize frees them as it ends, and the thread
// that runs scripts is the only one that uses them.
struct MCInterfaceSettings
{
	// The names that scripts gave the colors
	MCStringRef pen_color_name = nil;
	MCStringRef brush_color_name = nil;
	MCStringRef accent_color_name = nil;
	MCStringRef hilite_color_name = nil;
	MCStringRef selection_handle_color_name = nil;

	// The ids of the pictures that the paint tools use
	uint4 pen_pattern = PI_PATTERNS;
	uint4 brush_pattern = PI_PATTERNS;
	uint4 brush = 108;
	uint4 spray = 134;
	uint4 eraser = 102;

	// The dialogData, any value. The answer and ask commands pass it to their
	// dialogs, and take the answer from it (exec-dialog.cpp). It is nil, which
	// is nothing to a script, until there is one
	MCValueRef dialog_data = nil;

	// Which of its eight pictures the busy cursor shows next
	uint2 next_busy_cursor = 0;

	// These are only kept: they change nothing that the engine does
	bool pointer_focus = true;
	bool dont_use_navigation_services = false;
	bool shared_memory = false;
	uint2 extend_key = 5;
};

static MCInterfaceSettings s_settings;

// And what they keep for the rest of the engine to read (interface-settings.h)
static MCPaintToolSettings s_paint_tools;
static MCPointerSettings s_pointer;
static MCRateSettings s_rates;
static MCWindowSettings s_windows;
static MCControlSettings s_controls;
static MCFormatSettings s_formats;
static MCSystemColorSettings s_system_colors;
static Linkatts s_links;

static_assert(MCPaintToolSettings() . round_radius == DEFAULT_RADIUS,
              "the roundRadius begins as the radius of a round rect graphic");

const MCPaintToolSettings& MCInterfacePaintToolSettings(void)
{
	return s_paint_tools;
}

const MCPointerSettings& MCInterfacePointerSettings(void)
{
	return s_pointer;
}

const MCRateSettings& MCInterfaceRateSettings(void)
{
	return s_rates;
}

const MCWindowSettings& MCInterfaceWindowSettings(void)
{
	return s_windows;
}

const MCControlSettings& MCInterfaceControlSettings(void)
{
	return s_controls;
}

const MCFormatSettings& MCInterfaceFormatSettings(void)
{
	return s_formats;
}

const MCSystemColorSettings& MCInterfaceSystemColorSettings(void)
{
	return s_system_colors;
}

const Linkatts& MCInterfaceLinkSettings(void)
{
	return s_links;
}

void MCInterfaceChangeSystemColors(const MCSystemColorSettings& p_colors)
{
	s_system_colors = p_colors;
}

// Blue, red when it is clicked and purple once it has been, underlined; the colors have
// no names
static Linkatts default_links(void)
{
	Linkatts t_links;
	t_links . color = MCColor{0, 0, 0xEFBE};
	t_links . colorname = nil;
	t_links . hilitecolor = MCColor{0xFFFF, 0, 0};
	t_links . hilitecolorname = nil;
	t_links . visitedcolor = MCColor{0x5144, 0x1861, 0x8038};
	t_links . visitedcolorname = nil;
	t_links . underline = True;
	return t_links;
}

// X_clear_globals calls this, long before MCInterfaceInitialize: the screen and
// the template objects are made between the two, and may read a setting
void MCInterfaceInitializeSettings(void)
{
	s_paint_tools = MCPaintToolSettings();
	s_pointer = MCPointerSettings();
	s_rates = MCRateSettings();
	s_windows = MCWindowSettings();
	s_controls = MCControlSettings();
	s_formats = MCFormatSettings();
	s_system_colors = MCSystemColorSettings();
	s_links = default_links();
}

void MCInterfaceResetPaintToolSettings(void)
{
	s_paint_tools . centered = false;
	s_paint_tools . filled = false;
	s_paint_tools . grid = false;
	s_paint_tools . grid_size = 8;
	s_paint_tools . line_size = 1;
	s_paint_tools . poly_sides = 4;
	s_paint_tools . round_ends = false;
	s_paint_tools . slices = 16;
	MCInterfacePickPenColor(MCPaintToolSettings() . pen_color);
	MCInterfacePickBrushColor(MCPaintToolSettings() . brush_color);
}

void MCInterfaceChangePaintColors(const MCColor& p_pen, const MCColor& p_brush)
{
	s_paint_tools . pen_color = p_pen;
	s_paint_tools . brush_color = p_brush;
}

void MCInterfacePickPenColor(const MCColor& p_color)
{
	MCPatternFree(s_paint_tools . pen_pattern);
	s_paint_tools . pen_color = p_color;
}

void MCInterfacePickBrushColor(const MCColor& p_color)
{
	MCPatternFree(s_paint_tools . brush_pattern);
	s_paint_tools . brush_color = p_color;
}

static void set_dashes(const uint1 *p_dashes, uint2 p_count)
{
	MCMemoryDeleteArray(const_cast<uint1 *>(s_paint_tools . dashes));
	s_paint_tools . dashes = p_dashes;
	s_paint_tools . dash_count = p_count;
}

// The stackFileType that an engine begins with: one whose own file has a name that
// begins with "rev" makes MetaCard's
static MCStringRef default_stack_file_type(void)
{
	uindex_t t_name;
	if (!MCStringLastIndexOfChar(MCStartupGetEnginePath(), PATH_SEPARATOR, MCStringGetLength(MCStartupGetEnginePath()), kMCStringOptionCompareExact, t_name))
		t_name = 0;
	else
		t_name++;
	
	if (MCStringFind(MCStartupGetEnginePath(), MCRangeMake(t_name, 3), MCSTR("rev"), kMCStringOptionCompareExact, nil))
		return MCSTR("MCRDMSTK");
	return MCSTR("RevoRSTK");
}

void MCInterfaceInitialize(MCExecContext& ctxt)
{
	s_settings = MCInterfaceSettings();
	s_formats . stack_file_type = MCValueRetain(default_stack_file_type());
	s_windows . system_file_selector = MCscreen -> hasfeature(PLATFORM_FEATURE_OS_FILE_DIALOGS);
	s_windows . system_color_selector = MCscreen -> hasfeature(PLATFORM_FEATURE_OS_COLOR_DIALOGS);
	s_windows . system_print_selector = MCscreen -> hasfeature(PLATFORM_FEATURE_OS_PRINT_DIALOGS);
	MCInterfaceBackdropInit(ctxt, MCbackdrop);
	MCbackdroppattern = nil;
	MCiconid = 0;
	MCiconmenu = (MCStringRef)MCValueRetain(kMCEmptyString);
	MCstatusiconid = 0;
	MCstatusiconmenu = (MCStringRef)MCValueRetain(kMCEmptyString);
	MCstatusicontooltip = (MCStringRef)MCValueRetain(kMCEmptyString);
}

void MCInterfaceFinalize(MCExecContext& ctxt)
{
	MCValueRelease(s_settings . pen_color_name);
	MCValueRelease(s_settings . brush_color_name);
	MCValueRelease(s_settings . accent_color_name);
	MCValueRelease(s_settings . hilite_color_name);
	MCValueRelease(s_settings . selection_handle_color_name);
	MCValueRelease(s_settings . dialog_data);
	s_settings = MCInterfaceSettings();
	MCValueRelease(s_formats . stack_file_type);
	s_formats . stack_file_type = nil;
	MCValueRelease(s_links . colorname);
	MCValueRelease(s_links . hilitecolorname);
	MCValueRelease(s_links . visitedcolorname);
	s_links = default_links();
	set_dashes(nil, 0);
	MCInterfaceBackdropFree(ctxt, MCbackdrop);
	MCValueRelease(MCiconmenu);
	MCValueRelease(MCstatusiconmenu);
	MCValueRelease(MCstatusicontooltip);
}

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

void MCInterfaceGetDialogData(MCExecContext& ctxt, MCValueRef& r_value)
{
	r_value = MCValueRetain(s_settings . dialog_data != nil ? s_settings . dialog_data : kMCNull);
}

void MCInterfaceSetDialogData(MCExecContext& ctxt, MCValueRef p_value)
{
	MCValueRef t_value;
	if (!MCValueCopy(p_value, t_value))
	{
		ctxt . Throw();
		return;
	}
	MCValueRelease(s_settings . dialog_data);
	s_settings . dialog_data = t_value;
}

////////////////////////////////////////////////////////////////////////////////

void MCInterfaceGetLookAndFeel(MCExecContext& ctxt, intenum_t& r_value)
{
	if (MCThemeGetCurrent() != nil)
		r_value = LF_AM;
	else
		r_value = MCThemeGetLook();
}

void MCInterfaceSetLookAndFeel(MCExecContext& ctxt, intenum_t p_value)
{
	// (A handler of the messages about the focus may delete the field)
	MCFieldHandle oldactive(MCField::getactive());
	if (oldactive)
		oldactive->kunfocus();
	if (MCThemeSetLook(p_value))
	{
		if (IsMacEmulatedLF())
		{
			MCTemplatesGetScrollbar()->alloccolors();
			MCTemplatesGetButton()->allocicons();
		}

		// MW-2011-08-17: [[ Redraw ]] Changing theme means we must dirty
		//   everything.
		MCRedrawDirtyScreen();
	}
	if (oldactive)
		oldactive->kfocus();
}

void MCInterfaceGetScreenMouseLoc(MCExecContext& ctxt, MCPoint& r_value)
{
	int2 mx, my;
	MCscreen->querymouse(mx, my);
	r_value . x = mx;
	r_value . y = my;
}

void MCInterfaceSetScreenMouseLoc(MCExecContext& ctxt, MCPoint p_value)
{
	MCscreen->setmouse(p_value . x, p_value . y);
}

////////////////////////////////////////////////////////////////////////////////

void MCInterfaceGetBackdrop(MCExecContext& ctxt, MCInterfaceBackdrop& r_backdrop)
{
	MCInterfaceBackdropCopy(ctxt, MCbackdrop, r_backdrop);
}

void MCInterfaceSetBackdrop(MCExecContext& ctxt, const MCInterfaceBackdrop& p_backdrop)
{
	if (MCInterfaceBackdropIsEqualTo(p_backdrop, MCbackdrop))
		return;
	
	MCInterfaceBackdropFree(ctxt, MCbackdrop);
	MCInterfaceBackdropCopy(ctxt, p_backdrop, MCbackdrop);
	if (ctxt . HasError())
		return;

	if (MCbackdroppattern != nil)
	{
		MCPatternFree(MCbackdroppattern);
		MCbackdroppattern = nil;
	}

	switch (p_backdrop . type)
	{
	case kMCInterfaceBackdropTypeNone:
		MCscreen -> disablebackdrop();
		MCscreen -> configurebackdrop(MCscreen -> getwhite(), NULL, nil);
		return;
	case kMCInterfaceBackdropTypeColor:
		MCscreen -> configurebackdrop(MCbackdrop . named_color . color, nil, nil);
		MCscreen -> enablebackdrop();
		break;
	case kMCInterfaceBackdropTypePattern:
		MCbackdroppattern = MCPatternAllocate(p_backdrop . pattern, ctxt . GetObject());
		MCscreen -> configurebackdrop(MCbackdrop . named_color . color, MCbackdroppattern, nil);
		MCscreen -> enablebackdrop();
		break;
	}
}

void MCInterfaceGetBufferImages(MCExecContext& ctxt, bool &r_value)
{
	r_value = s_controls . buffer_hidden_images;
}

void MCInterfaceSetBufferImages(MCExecContext& ctxt, bool p_value)
{
	s_controls . buffer_hidden_images = p_value;
}

MCHiddenImagesAreOpened::MCHiddenImagesAreOpened(void)
	: m_before(s_controls . buffer_hidden_images)
{
	s_controls . buffer_hidden_images = true;
}

MCHiddenImagesAreOpened::~MCHiddenImagesAreOpened(void)
{
	s_controls . buffer_hidden_images = m_before;
}

void MCInterfaceGetSystemFileSelector(MCExecContext& ctxt, bool &r_value)
{
	r_value = s_windows . system_file_selector;
}

void MCInterfaceSetSystemFileSelector(MCExecContext& ctxt, bool p_value)
{
	s_windows . system_file_selector = p_value;
}

void MCInterfaceGetSystemColorSelector(MCExecContext& ctxt, bool &r_value)
{
	r_value = s_windows . system_color_selector;
}

void MCInterfaceSetSystemColorSelector(MCExecContext& ctxt, bool p_value)
{
	s_windows . system_color_selector = p_value;
}

void MCInterfaceGetSystemPrintSelector(MCExecContext& ctxt, bool &r_value)
{
	r_value = s_windows . system_print_selector;
}

void MCInterfaceSetSystemPrintSelector(MCExecContext& ctxt, bool p_value)
{
	s_windows . system_print_selector = p_value;
}

////////////////////////////////////////////////////////////////////////////////

void get_interface_color(const MCColor& p_color, MCStringRef p_color_name, MCInterfaceNamedColor& r_color)
{
	r_color . name = p_color_name != nil ? (MCStringRef)MCValueRetain(p_color_name) : nil;
	r_color . color = p_color;
}

void set_interface_color(MCColor& x_color, MCStringRef& x_color_name, const MCInterfaceNamedColor& p_color)
{
	if (x_color_name != nil)
		MCValueRelease(x_color_name);
	x_color_name = p_color . name != nil ? (MCStringRef)MCValueRetain(p_color . name) : nil;
	x_color = p_color . color;
}

void MCInterfaceGetPaintCompression(MCExecContext& ctxt, intenum_t& r_value)
{
	r_value = s_formats . paint_compression;
}

void MCInterfaceSetPaintCompression(MCExecContext& ctxt, intenum_t p_value)
{
	s_formats . paint_compression = (Export_format)p_value;
}

//////////

void MCInterfaceGetBrushBackColor(MCExecContext& ctxt, MCValueRef& r_color)
{
	r_color = MCValueRetain(kMCEmptyString);
}

void MCInterfaceSetBrushBackColor(MCExecContext& ctxt, MCValueRef color)
{
	// NO-OP
}

void MCInterfaceGetPenBackColor(MCExecContext& ctxt, MCValueRef& r_color)
{
	r_color = MCValueRetain(kMCEmptyString);
}

void MCInterfaceSetPenBackColor(MCExecContext& ctxt, MCValueRef color)
{
	// NO-OP
}

//////////

void MCInterfaceGetBrushColor(MCExecContext& ctxt, MCInterfaceNamedColor& r_color)
{
	get_interface_color(s_paint_tools . brush_color, s_settings . brush_color_name, r_color);
}

void MCInterfaceSetBrushColor(MCExecContext& ctxt, const MCInterfaceNamedColor& p_color)
{
	MCImage::forgetedited();
	MCPatternFree(s_paint_tools . brush_pattern);
	set_interface_color(s_paint_tools . brush_color, s_settings . brush_color_name, p_color);
}

void MCInterfaceGetPenColor(MCExecContext& ctxt, MCInterfaceNamedColor& r_color)
{
	get_interface_color(s_paint_tools . pen_color, s_settings . pen_color_name, r_color);
}

void MCInterfaceSetPenColor(MCExecContext& ctxt, const MCInterfaceNamedColor& p_color)
{
	MCImage::forgetedited();
	MCPatternFree(s_paint_tools . pen_pattern);
	set_interface_color(s_paint_tools . pen_color, s_settings . pen_color_name, p_color);
}

void MCInterfaceGetBrushPattern(MCExecContext& ctxt, uinteger_t*& r_pattern)
{
    // PI_PATTERNS should return empty
    if (s_settings . brush_pattern == PI_PATTERNS)
        r_pattern = nil;
    else if (s_settings . brush_pattern <= PI_END && s_settings . brush_pattern > PI_PATTERNS)
        *r_pattern = s_settings . brush_pattern - PI_PATTERNS;
    else
        *r_pattern = s_settings . brush_pattern;
}

void MCInterfaceSetBrushPattern(MCExecContext& ctxt, uinteger_t* pattern)
{
    MCPatternRef newpm;
    newpm = nil;
    
    // Setting to 0 should clear
    if (pattern != nil && *pattern != 0)
    {
        if (*pattern <= PI_END - PI_PATTERNS)
            *pattern += PI_PATTERNS;
        
        newpm = MCPatternAllocate(*pattern, ctxt . GetObject());
        if (newpm == None)
        {
            ctxt . LegacyThrow(EE_PROPERTY_BRUSHPATNOIMAGE);
            return;
        }
        s_settings . brush_pattern = *pattern;
    }
    else
        s_settings . brush_pattern = PI_PATTERNS;
    
	MCImage::forgetedited();
	MCPatternFree(s_paint_tools . brush_pattern);
	s_paint_tools . brush_pattern = newpm;
}

void MCInterfaceGetPenPattern(MCExecContext& ctxt, uinteger_t*& r_pattern)
{
    // PI_PATTERNS should return empty
    if (s_settings . pen_pattern == PI_PATTERNS)
        r_pattern = nil;
    else if (s_settings . pen_pattern <= PI_END && s_settings . pen_pattern > PI_PATTERNS)
        *r_pattern = s_settings . pen_pattern - PI_PATTERNS;
    else
        *r_pattern = s_settings . pen_pattern;
}

void MCInterfaceSetPenPattern(MCExecContext& ctxt, uinteger_t* pattern)
{
    MCPatternRef newpm;
    newpm = nil;
    
    // Setting to 0 should clear
    if (pattern != nil && *pattern != 0)
    {
        if (*pattern <= PI_END - PI_PATTERNS)
            *pattern += PI_PATTERNS;
        
        newpm = MCPatternAllocate(*pattern, ctxt . GetObject());
        if (newpm == nil)
        {
            ctxt . LegacyThrow(EE_PROPERTY_PENPATNOIMAGE);
            return;
        }
        s_settings . pen_pattern = *pattern;
    }
    else
        s_settings . pen_pattern = PI_PATTERNS;
    
	MCImage::forgetedited();
	MCPatternFree(s_paint_tools . pen_pattern);
	s_paint_tools . pen_pattern = newpm;
}

void MCInterfaceGetFilled(MCExecContext& ctxt, bool& r_filled)
{
	r_filled = s_paint_tools . filled;
}

void MCInterfaceSetFilled(MCExecContext& ctxt, bool p_filled)
{
	s_paint_tools . filled = p_filled;
}

void MCInterfaceGetPolySides(MCExecContext& ctxt, uinteger_t& r_sides)
{
	r_sides = s_paint_tools . poly_sides;
}

void MCInterfaceSetPolySides(MCExecContext& ctxt, uinteger_t p_sides)
{
	s_paint_tools . poly_sides = MCU_max(3U, MCU_min(p_sides, (uinteger_t)MCscreen->getmaxpoints()));
}

void MCInterfaceGetLineSize(MCExecContext& ctxt, uinteger_t& r_size)
{
	r_size = s_paint_tools . line_size;
}

void MCInterfaceSetLineSize(MCExecContext& ctxt, uinteger_t p_size)
{
	s_paint_tools . line_size = p_size;
}

void MCInterfaceGetRoundRadius(MCExecContext& ctxt, uinteger_t& r_radius)
{
	r_radius = s_paint_tools . round_radius;
}

void MCInterfaceSetRoundRadius(MCExecContext& ctxt, uinteger_t p_radius)
{
	s_paint_tools . round_radius = p_radius;
}

void MCInterfaceGetStartAngle(MCExecContext& ctxt, uinteger_t& r_angle)
{
	r_angle = s_paint_tools . start_angle;
}

void MCInterfaceSetStartAngle(MCExecContext& ctxt, uinteger_t p_angle)
{
	s_paint_tools . start_angle = p_angle % 360;
}

void MCInterfaceGetArcAngle(MCExecContext& ctxt, uinteger_t& r_angle)
{
	r_angle = s_paint_tools . arc_angle;
}

void MCInterfaceSetArcAngle(MCExecContext& ctxt, uinteger_t p_angle)
{
	s_paint_tools . arc_angle = p_angle % 361;
}

void MCInterfaceGetRoundEnds(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_paint_tools . round_ends;
}

void MCInterfaceSetRoundEnds(MCExecContext& ctxt, bool p_value)
{
	s_paint_tools . round_ends = p_value;
}

void MCInterfaceGetDashes(MCExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_dashes)
{
    MCAutoArray<uinteger_t> t_dashes;
    
    for (uindex_t i = 0; i < s_paint_tools . dash_count; i++)
        t_dashes . Push(s_paint_tools . dashes[i]);
    
    t_dashes . Take(r_dashes, r_count);
}

void MCInterfaceSetDashes(MCExecContext& ctxt, uindex_t p_count, uinteger_t* p_dashes)
{
    MCAutoArray<uint1> t_dashes;
    
    uint1 *newdashes = nil;
    uint2 newndashes = 0;
    uint4 t_dash_length = 0;
    uindex_t t_new_count;
    
    for (uindex_t i = 0; i < p_count; i++)
    {
        if (p_dashes[i] >= 256)
        {
            ctxt . LegacyThrow(EE_GRAPHIC_NAN);
            return;
        }
        t_dashes . Push((uint1)p_dashes[i]);
        t_dash_length += p_dashes[i];
    }
    
    t_dashes . Take(newdashes, t_new_count);
    newndashes = t_new_count;
    
    // OXT-Beyond: the dashes are C heap memory (MCAutoArray made them), so
    //   they are freed with MCMemoryDeleteArray, not delete.
    if (newndashes > 0 && t_dash_length == 0)
    {
        MCMemoryDeleteArray(newdashes);
        newdashes = nil;
        newndashes = 0;
    }
    
	set_dashes(newdashes, newndashes);
}

////////////////////////////////////////////////////////////////////////////////

void MCInterfaceGetRecentCards(MCExecContext& ctxt, MCStringRef& r_cards)
{
	if (MCRecentCardsCopyList(ctxt, nil, P_LONG_ID, r_cards))
		return;

	ctxt . Throw();
}

void MCInterfaceGetRecentNames(MCExecContext& ctxt, MCStringRef& r_names)
{
	if (MCRecentCardsCopyList(ctxt, nil, P_SHORT_NAME, r_names))
		return;

	ctxt . Throw();
}

void MCInterfaceGetEditBackground(MCExecContext& ctxt, bool& r_value)
{
	MCdefaultstackptr -> getboolprop(ctxt, 0, P_EDIT_BACKGROUND, False, r_value);
}

void MCInterfaceSetEditBackground(MCExecContext& ctxt, bool p_new_value)
{
	MCdefaultstackptr -> setboolprop(ctxt, 0, P_EDIT_BACKGROUND, False, p_new_value);
}

void MCInterfaceGetLockScreen(MCExecContext& ctxt, bool& r_value)
{
	// MW-2011-08-18: [[ Redraw ]] Update to use redraw.
	r_value = MCRedrawIsScreenLocked();
}

void MCInterfaceSetLockScreen(MCExecContext& ctxt, bool p_new_lock)
{
	// MW-2011-08-18: [[ Redraw ]] Update to use redraw methods.
	if (p_new_lock)
		MCRedrawLockScreen();
	else
		MCRedrawUnlockScreenWithEffects();
}

////////////////////////////////////////////////////////////////////////////////

void MCInterfaceGetAccentColor(MCExecContext& ctxt, MCInterfaceNamedColor& r_color)
{
	get_interface_color(s_system_colors . accent_color, s_settings . accent_color_name, r_color);
}

void MCInterfaceSetAccentColor(MCExecContext& ctxt, const MCInterfaceNamedColor& p_color)
{
	set_interface_color(s_system_colors . accent_color, s_settings . accent_color_name, p_color);
}

void MCInterfaceGetHiliteColor(MCExecContext& ctxt, MCInterfaceNamedColor& r_color)
{
	get_interface_color(s_system_colors . hilite_color, s_settings . hilite_color_name, r_color);
}

void MCInterfaceSetHiliteColor(MCExecContext& ctxt, const MCInterfaceNamedColor& p_color)
{
	set_interface_color(s_system_colors . hilite_color, s_settings . hilite_color_name, p_color);
}

void MCInterfaceGetLinkColor(MCExecContext& ctxt, MCInterfaceNamedColor& r_color)
{
	get_interface_color(s_links . color, s_links . colorname, r_color);
}

void MCInterfaceSetLinkColor(MCExecContext& ctxt, const MCInterfaceNamedColor& p_color)
{
	set_interface_color(s_links . color, s_links . colorname, p_color);
	
	// MW-2011-08-17: [[ Redraw ]] Global property could affect anything so dirty screen.
	MCRedrawDirtyScreen();
}

void MCInterfaceGetLinkHiliteColor(MCExecContext& ctxt, MCInterfaceNamedColor& r_color)
{
	// PM-2015-10-26: [[ Bug 16280 ]] Make sure the correct color is returned
	get_interface_color(s_links . hilitecolor, s_links . hilitecolorname, r_color);
}

void MCInterfaceSetLinkHiliteColor(MCExecContext& ctxt, const MCInterfaceNamedColor& p_color)
{
	set_interface_color(s_links . hilitecolor, s_links . hilitecolorname, p_color);
	
	// MW-2011-08-17: [[ Redraw ]] Global property could affect anything so dirty screen.
	MCRedrawDirtyScreen();
}

void MCInterfaceGetLinkVisitedColor(MCExecContext& ctxt, MCInterfaceNamedColor& r_color)
{
	get_interface_color(s_links . visitedcolor, s_links . visitedcolorname, r_color);
}

void MCInterfaceSetLinkVisitedColor(MCExecContext& ctxt, const MCInterfaceNamedColor& p_color)
{
	set_interface_color(s_links . visitedcolor, s_links . visitedcolorname, p_color);
	
	// MW-2011-08-17: [[ Redraw ]] Global property could affect anything so dirty screen.
	MCRedrawDirtyScreen();
}

void MCInterfaceGetUnderlineLinks(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_links . underline == True;
}

void MCInterfaceSetUnderlineLinks(MCExecContext& ctxt, bool p_value)
{
	MCInterfaceChangeUnderlineLinks(p_value);
	
	// MW-2011-08-17: [[ Redraw ]] Global property could affect anything so dirty screen.
	MCRedrawDirtyScreen();
}

////////////////////////////////////////////////////////////////////////////////

void MCInterfaceGetSelectGroupedControls(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_controls . select_grouped_controls;
}

void MCInterfaceSetSelectGroupedControls(MCExecContext& ctxt, bool p_value)
{
	s_controls . select_grouped_controls = p_value;
}

////////////////////////////////////////////////////////////////////////////////

void MCInterfaceGetIcon(MCExecContext& ctxt, uinteger_t& r_icon)
{
	r_icon = MCiconid;
}

void MCInterfaceSetIcon(MCExecContext& ctxt, uinteger_t p_icon)
{
	MCiconid = p_icon;
	MCscreen -> seticon(MCiconid);
}

void MCInterfaceGetIconMenu(MCExecContext& ctxt, MCStringRef& r_menu)
{
	r_menu = (MCStringRef)MCValueRetain(MCiconmenu);
}

void MCInterfaceSetIconMenu(MCExecContext& ctxt, MCStringRef p_menu)
{
	MCValueAssign(MCiconmenu, p_menu);
	MCscreen -> seticonmenu(MCiconmenu);
}

void MCInterfaceGetStatusIcon(MCExecContext& ctxt, uinteger_t& r_icon)
{
	r_icon = MCstatusiconid;
}

void MCInterfaceSetStatusIcon(MCExecContext& ctxt, uinteger_t p_icon)
{
	if (MCstatusiconid == p_icon)
		return;
		
	MCstatusiconid = p_icon;
	MCscreen -> configurestatusicon(MCstatusiconid, MCstatusiconmenu, MCstatusicontooltip);
}

void MCInterfaceGetStatusIconToolTip(MCExecContext& ctxt, MCStringRef& r_tooltip)
{
	r_tooltip = (MCStringRef)MCValueRetain(MCstatusicontooltip);
}

void MCInterfaceSetStatusIconToolTip(MCExecContext& ctxt, MCStringRef p_tooltip)
{
	MCValueAssign(MCstatusicontooltip, p_tooltip);
	MCscreen -> configurestatusicon(MCstatusiconid, MCstatusiconmenu, MCstatusicontooltip);
}

void MCInterfaceGetStatusIconMenu(MCExecContext& ctxt, MCStringRef& r_icon_menu)
{
	r_icon_menu = (MCStringRef)MCValueRetain(MCstatusiconmenu);
}

void MCInterfaceSetStatusIconMenu(MCExecContext& ctxt, MCStringRef p_icon_menu)
{
	MCValueAssign(MCstatusiconmenu, p_icon_menu);
	MCscreen -> configurestatusicon(MCstatusiconid, MCstatusiconmenu, MCstatusicontooltip);
}

////////////////////////////////////////////////////////////////////////////////

void MCInterfaceGetAllowInlineInput(MCExecContext& ctxt, bool &r_value)
{
	r_value = s_controls . allow_inline_input;
}

void MCInterfaceSetAllowInlineInput(MCExecContext& ctxt, bool p_value)
{
	s_controls . allow_inline_input = p_value;
}

void MCInterfaceGetDragDelta(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_pointer . drag_delta;
}

void MCInterfaceSetDragDelta(MCExecContext& ctxt, uinteger_t p_value)
{
	s_pointer . drag_delta = p_value;
}

void MCInterfaceGetStackFileType(MCExecContext& ctxt, MCStringRef& r_value)
{
	r_value = MCValueRetain(s_formats . stack_file_type);
}

void MCInterfaceSetStackFileType(MCExecContext& ctxt, MCStringRef p_value)
{
	MCValueAssign(s_formats . stack_file_type, p_value);
}

void MCInterfaceGetStackFileVersion(MCExecContext& ctxt, MCInterfaceStackFileVersion& r_value)
{
    r_value . version = s_formats . stack_file_version;
}

void MCInterfaceSetStackFileVersion(MCExecContext& ctxt, const MCInterfaceStackFileVersion& p_version)
{
	s_formats . stack_file_version = p_version . version;
}

////////////////////////////////////////////////////////////////////////////////

void MCInterfaceGetProcessType(MCExecContext& ctxt, intenum_t& r_value)
{
	r_value = MCS_processtypeisforeground() ? 1 : 0;
}

void MCInterfaceSetProcessType(MCExecContext& ctxt, intenum_t p_value)
{
	bool t_wants_foreground;
	if (p_value == 0)
		t_wants_foreground = false;
	else
		t_wants_foreground = true;
		
	if (MCS_changeprocesstype(t_wants_foreground))
		return;
		
	ctxt . LegacyThrow(EE_PROCESSTYPE_NOTPOSSIBLE);
}

////////////////////////////////////////////////////////////////////////////////

void MCInterfaceGetShowInvisibles(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_controls . show_invisibles;
}

void MCInterfaceSetShowInvisibles(MCExecContext& ctxt, bool p_value)
{
	s_controls . show_invisibles = p_value;
	
	// MW-2011-08-17: [[ Redraw ]] Things are now visible that weren't before so dirty the screen.
	MCRedrawDirtyScreen();
}

void MCInterfaceSetCursor(MCExecContext& ctxt, uinteger_t& r_id, bool p_is_default, MCCursorRef& r_cursor)
{
	if (r_id < PI_NCURSORS)
	{
		if (!p_is_default && r_id == PI_BUSY)
		{
			r_id = PI_BUSY1 + s_settings . next_busy_cursor;
			s_settings . next_busy_cursor = (s_settings . next_busy_cursor + 1) & 0x7;
		}
		r_cursor = MCCursorsGetStandard(r_id);
	}
	else
	{
		// MW-2009-02-02: [[ Improved image search ]]
		// Search for the appropriate image object using the standard method - note
		// here we use the object attached to the execution context rather than the
		// 'parent' - this ensures that the search follows the use of behavior.
		MCImage *newim;
		newim = ctxt . GetObject() -> resolveimageid(r_id);
		
		if (newim == nil)
		{
			if (r_id == 28)
				r_cursor = MCCursorsGetStandard(PI_HAND);
			else if (r_id == 29)
				r_cursor = MCCursorsGetStandard(PI_ARROW);
			else
			{
				ctxt . LegacyThrow(EE_PROPERTY_CURSORNOIMAGE);
				return;
			}
		}
		else
			r_cursor = newim->getcursor(p_is_default);
	}
}

// SN-2015-07-29: [[ Bug 15649 ]] The cursor can be empty - it is optional
void MCInterfaceGetCursor(MCExecContext& ctxt, uinteger_t*& r_value)
{
    if (!MCCursorsGetForScript(*r_value))
        r_value = NULL;
}

void MCInterfaceSetCursor(MCExecContext& ctxt, uinteger_t* p_value)
{
	MCCursorRef t_cursor = nullptr;

    uinteger_t t_cursor_id;
    if (p_value == NULL)
        t_cursor_id = 0;
    else
        t_cursor_id = *p_value;

    MCInterfaceSetCursor(ctxt, t_cursor_id, false, t_cursor);
    // PM-2015-03-17: [[ Bug 14965 ]] Error check to prevent a crash if cursor image not found
	if (t_cursor != nil && !ctxt.HasError())
	{
		MCCursorsSetForScript(t_cursor, t_cursor_id);
		if (MCInputGetMouseStack() != nil)
			MCInputGetMouseStack()->resetcursor(True);
		else
			MCdefaultstackptr->resetcursor(True);
	}
}

void MCInterfaceGetDefaultCursor(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = MCCursorsGetDefaultId();
}

void MCInterfaceSetDefaultCursor(MCExecContext& ctxt, uinteger_t p_value)
{
	MCCursorRef t_cursor = nullptr;
	MCInterfaceSetCursor(ctxt, p_value, true, t_cursor);
	
    // PM-2015-06-17: [[ Bug 15200 ]] Default cursor should reset when set to empty, thus t_cursor *can* be nil
    MCCursorsSetDefault(t_cursor, p_value);
    if (MCInputGetMouseStack() != nil)
        MCInputGetMouseStack()->resetcursor(True);
    else
        MCdefaultstackptr->resetcursor(True);

}
void MCInterfaceGetDefaultStack(MCExecContext& ctxt, MCStringRef& r_value)
{
	MCAutoValueRef t_value;
	if (MCdefaultstackptr -> names(P_NAME, &t_value))
		if (ctxt.ConvertToString(*t_value, r_value))
			return;
	
	ctxt.Throw();
}

void MCInterfaceSetDefaultStack(MCExecContext& ctxt, MCStringRef p_value)
{
    MCNewAutoNameRef t_name;
    MCNameCreate(p_value, &t_name);
	MCStack *sptr;
	sptr = MCdefaultstackptr->findstackname(*t_name);
	
	if (sptr == nil)
	{
		ctxt . LegacyThrow(EE_PROPERTY_NODEFAULTSTACK);
		return;
	}

	MCdefaultstackptr = MCstaticdefaultstackptr = sptr;
}

void MCInterfaceGetDefaultMenubar(MCExecContext& ctxt, MCNameRef& r_value)
{	
	MCGroup *t_menubar;
	t_menubar = MCMenusGetDefaultMenubar();
	if (t_menubar == nil)
	{
		r_value = MCValueRetain(kMCEmptyName);
		return;
	}
	else
	{
		MCAutoValueRef t_value;
		MCAutoStringRef t_string;
		if (t_menubar->names(P_LONG_NAME, &t_value))
			if (ctxt.ConvertToString(*t_value, &t_string))
				if (MCNameCreate(*t_string, r_value))
					return;
	}

	ctxt . Throw();
}

void MCInterfaceSetDefaultMenubar(MCExecContext& ctxt, MCNameRef p_value)
{
	MCGroup *gptr = (MCGroup *)MCdefaultstackptr->getobjname(CT_GROUP, p_value);
																	 
	if (gptr == NULL)
	{
        // AL-2014-10-31: [[ Bug 13884 ]] Resolve chunk properly if the name is not found
        //  so that setting the defaultMenubar by the long id of a group works.
        MCObjectPtr t_object;
        if (!MCInterfaceTryToResolveObject(ctxt, MCNameGetString(p_value), t_object) ||
            t_object . object -> gettype() != CT_GROUP)
        {
            ctxt . LegacyThrow(EE_PROPERTY_NODEFAULTMENUBAR);
            return;
        }
        gptr = (MCGroup *)t_object . object;
	}
	
	MCMenusSetDefaultMenubar(gptr);
	MCscreen->updatemenubar(False);
}
void MCInterfaceGetDragSpeed(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_rates . drag_speed;
}

void MCInterfaceSetDragSpeed(MCExecContext& ctxt, uinteger_t p_value)
{
	MCInterfaceChangeDragSpeed(p_value);
}

void MCInterfaceChangeDragSpeed(uint2 p_speed)
{
	s_rates . drag_speed = p_speed;
}

void MCInterfaceGetMoveSpeed(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_rates . move_speed;
}

void MCInterfaceSetMoveSpeed(MCExecContext& ctxt, uinteger_t p_value)
{
	s_rates . move_speed = p_value;
}

void MCInterfaceGetLockCursor(MCExecContext& ctxt, bool& r_value)
{
	r_value = MCCursorsAreLocked();
}

void MCInterfaceSetLockCursor(MCExecContext& ctxt, bool p_value)
{
	MCCursorsSetLocked(p_value);
	if (!p_value)
		ctxt . GetObject()->getstack()->resetcursor(True);
}

void MCInterfaceGetLockErrors(MCExecContext& ctxt, bool& r_value)
{
	r_value = MClockerrors == True;
}

void MCInterfaceSetLockErrors(MCExecContext& ctxt, bool p_value)
{			
	MCerrorlockptr = ctxt . GetObject();
	MClockerrors = p_value ? True : False;
}

void MCInterfaceGetLockMenus(MCExecContext& ctxt, bool& r_value)
{
	r_value = MCMenusAreLocked();
}

void MCInterfaceSetLockMenus(MCExecContext& ctxt, bool p_value)
{
	MCMenusSetLocked(p_value);
	MCscreen->updatemenubar(True);
}

void MCInterfaceGetLockMessages(MCExecContext& ctxt, bool& r_value)
{
	r_value = MClockmessages == True;
}

void MCInterfaceSetLockMessages(MCExecContext& ctxt, bool p_value)
{
	MClockmessages = p_value ? True : False;
}

void MCInterfaceGetLockMoves(MCExecContext& ctxt, bool& r_value)
{
	r_value = MCscreen->getlockmoves() == True;
}

void MCInterfaceSetLockMoves(MCExecContext& ctxt, bool p_value)
{
	MCscreen -> setlockmoves(p_value ? True : False);
}

void MCInterfaceGetLockRecent(MCExecContext& ctxt, bool& r_value)
{
	r_value = MCRecentCardsIsLocked();
}

void MCInterfaceSetLockRecent(MCExecContext& ctxt, bool p_value)
{
	MCRecentCardsSetLocked(p_value);
}

////////////////////////////////////////////////////////////////////////////////

void MCInterfaceGetIdleRate(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_rates . idle_rate;
}

void MCInterfaceSetIdleRate(MCExecContext& ctxt, uinteger_t p_value)
{
	MCInterfaceChangeIdleRate(MCU_max(p_value, (uint4)1));
}

void MCInterfaceChangeIdleRate(int4 p_rate)
{
	s_rates . idle_rate = p_rate;
}

void MCInterfaceGetIdleTicks(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_rates . idle_rate * 60 / 1000;
}

void MCInterfaceSetIdleTicks(MCExecContext& ctxt, uinteger_t p_value)
{
	MCInterfaceChangeIdleRate(MCU_max(p_value * 1000 / 60, (uint4)1));
}

void MCInterfaceGetBlinkRate(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_rates . blink_rate;
}

void MCInterfaceSetBlinkRate(MCExecContext& ctxt, uinteger_t p_value)
{
	s_rates . blink_rate = MCU_max(p_value, (uint4)1);
}

void MCInterfaceGetRepeatRate(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_rates . repeat_rate;
}

void MCInterfaceSetRepeatRate(MCExecContext& ctxt, uinteger_t p_value)
{
	s_rates . repeat_rate = MCU_max(p_value, (uint4)1);
}

void MCInterfaceGetRepeatDelay(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_rates . repeat_delay;
}

void MCInterfaceSetRepeatDelay(MCExecContext& ctxt, uinteger_t p_value)
{
	s_rates . repeat_delay = p_value;
}

void MCInterfaceGetTypeRate(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_rates . typing_rate;
}

void MCInterfaceSetTypeRate(MCExecContext& ctxt, uinteger_t p_value)
{
	s_rates . typing_rate = p_value;
}

void MCInterfaceGetSyncRate(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_rates . sync_rate;
}

void MCInterfaceSetSyncRate(MCExecContext& ctxt, uinteger_t p_value)
{
	s_rates . sync_rate = MCU_max(p_value, (uint4)1);
}

void MCInterfaceGetEffectRate(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_rates . effect_rate;
}

void MCInterfaceSetEffectRate(MCExecContext& ctxt, uinteger_t p_value)
{
	s_rates . effect_rate = p_value;
}

void MCInterfaceGetDoubleDelta(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_pointer . double_delta;
}

void MCInterfaceSetDoubleDelta(MCExecContext& ctxt, uinteger_t p_value)
{
	s_pointer . double_delta = p_value;
}

void MCInterfaceGetDoubleTime(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_pointer . double_time;
}

void MCInterfaceSetDoubleTime(MCExecContext& ctxt, uinteger_t p_value)
{
	s_pointer . double_time = p_value;
}

void MCInterfaceGetTooltipDelay(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_rates . tool_tip_delay;
}

void MCInterfaceSetTooltipDelay(MCExecContext& ctxt, uinteger_t p_value)
{
	s_rates . tool_tip_delay = p_value;
}

////////////////////////////////////////////////////////////////////////////////

void MCInterfaceGetNavigationArrows(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_controls . navigation_arrows;
}

void MCInterfaceSetNavigationArrows(MCExecContext& ctxt, bool p_value)
{
	s_controls . navigation_arrows = p_value;
}

void MCInterfaceGetExtendKey(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_settings . extend_key;
}

void MCInterfaceSetExtendKey(MCExecContext& ctxt, uinteger_t p_value)
{
	s_settings . extend_key = p_value;
}

void MCInterfaceGetPointerFocus(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_settings . pointer_focus;
}

void MCInterfaceSetPointerFocus(MCExecContext& ctxt, bool p_value)
{
	s_settings . pointer_focus = p_value;
}

void MCInterfaceGetEmacsKeyBindings(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_controls . emacs_key_bindings;
}

void MCInterfaceSetEmacsKeyBindings(MCExecContext& ctxt, bool p_value)
{
	s_controls . emacs_key_bindings = p_value;
}

void MCInterfaceGetRaiseMenus(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_windows . raise_menus;
}

void MCInterfaceSetRaiseMenus(MCExecContext& ctxt, bool p_value)
{
	s_windows . raise_menus = p_value;
}

// OXT-Beyond: the modifierRawKeys, false by default. When it is true, on
// macOS a modifier key (Shift, Control, Option, Command, Caps Lock) pressed
// or let go of alone sends rawKeyDown and rawKeyUp with the key's code, as
// on Windows and Linux (mac-keyboard.mm, flagsChanged). macOS sends no key
// event for them, only a change of the modifiers, so stacks there have
// never had these messages, and may not expect them: opt-in. It changes
// nothing on other platforms, where they are always sent.
void MCInterfaceGetModifierRawKeys(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_controls . modifier_raw_keys;
}

void MCInterfaceSetModifierRawKeys(MCExecContext& ctxt, bool p_value)
{
	s_controls . modifier_raw_keys = p_value;
}

void MCInterfaceGetActivatePalettes(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_windows . activate_palettes;
}

void MCInterfaceSetActivatePalettes(MCExecContext& ctxt, bool p_value)
{
	s_windows . activate_palettes = p_value;
}

void MCInterfaceGetHidePalettes(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_windows . hide_palettes;
}

void MCInterfaceSetHidePalettes(MCExecContext& ctxt, bool p_value)
{
	s_windows . hide_palettes = p_value;
    // MW-2014-04-23: [[ Bug 12080 ]] Make sure we update the hidesOnSuspend of all palettes.
#ifdef _MAC_DESKTOP
    MCstacks->hidepaletteschanged();
#endif
}


void MCInterfaceGetRaisePalettes(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_windows . raise_palettes;
}

void MCInterfaceSetRaisePalettes(MCExecContext& ctxt, bool p_value)
{
	// MW-2004-11-17: On Linux, effect a restack if 'raisepalettes' is changed
	// MW-2004-11-24: Altered MCStacklst::restack to find right stack if passed NULL
	s_windows . raise_palettes = p_value;
#ifdef LINUX
	MCstacks -> restack(NULL);
#endif
}

void MCInterfaceGetRaiseWindows(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_windows . raise_windows;
}

void MCInterfaceSetRaiseWindows(MCExecContext& ctxt, bool p_value)
{
	s_windows . raise_windows = p_value;
	MCscreen -> enactraisewindows();
}

void MCInterfaceGetHideBackdrop(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_windows . hide_backdrop;
}

void MCInterfaceSetHideBackdrop(MCExecContext& ctxt, bool p_value)
{
	s_windows . hide_backdrop = p_value;
}

void MCInterfaceGetDontUseNavigationServices(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_settings . dont_use_navigation_services;
}

void MCInterfaceSetDontUseNavigationServices(MCExecContext& ctxt, bool p_value)
{
	s_settings . dont_use_navigation_services = p_value;
}

////////////////////////////////////////////////////////////////////////////////

void MCInterfaceGetProportionalThumbs(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_controls . proportional_thumbs;
}

void MCInterfaceSetProportionalThumbs(MCExecContext& ctxt, bool p_value)
{
	if (IsMacLFAM())
		return;

	s_controls . proportional_thumbs = p_value;
	
	// MW-2011-08-17: [[ Redraw ]] This affects the redraw of any scrollbar so dirty everything.
	MCRedrawDirtyScreen();
}

void MCInterfaceGetSharedMemory(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_settings . shared_memory;
}

void MCInterfaceSetSharedMemory(MCExecContext& ctxt, bool p_value)
{
	s_settings . shared_memory = p_value;
}

void MCInterfaceGetScreenGamma(MCExecContext& ctxt, double& r_value)
{
	r_value = s_formats . screen_gamma;
}

void MCInterfaceSetScreenGamma(MCExecContext& ctxt, double p_value)
{
	s_formats . screen_gamma = p_value;
}

void MCInterfaceGetSelectionMode(MCExecContext& ctxt, intenum_t& r_value)
{
	r_value = s_controls . select_intersecting ? 1 : 0;
}

void MCInterfaceSetSelectionMode(MCExecContext& ctxt, intenum_t p_value)
{
	s_controls . select_intersecting = p_value != 0;
}

void MCInterfaceGetSystemAppearance(MCExecContext& ctxt, intenum_t& r_value)
{
	MCSystemAppearance t_appearance;
	MCscreen->getsystemappearance(t_appearance);
	r_value = (intenum_t)t_appearance;
}

// OXT-Beyond: the useSystemWindowColor. When true, a stack on macOS with no
// backgroundColor of its own is drawn in the system's window colour (light
// grey, or dark in dark mode) instead of the white LiveCode has always used
// there (mac-theme.mm). False by default, so that existing stacks look as
// they did; Windows and Linux use the system's window colour already, so it
// changes nothing there. Every open stack is redrawn when it changes.
void MCInterfaceGetUseSystemWindowColor(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_windows . use_system_window_color;
}

void MCInterfaceSetUseSystemWindowColor(MCExecContext& ctxt, bool p_value)
{
	if (p_value == s_windows . use_system_window_color)
		return;
	s_windows . use_system_window_color = p_value;
	
	if (MCstacks == nil)
		return;
	MCStacknode *t_node = MCstacks->topnode();
	if (t_node != nil)
	{
		MCStacknode *t_start = t_node;
		do
		{
			MCStack *t_stack = t_node->getstack();
			if (t_stack != NULL)
				t_stack->dirtyall();
			t_node = t_node->next();
		} while (t_node != nil && t_node != t_start);
	}
}

// OXT-Beyond: the useDesktopAppearance (seth's decision, 2026-10-31). On
// Linux the systemAppearance has always been "light", whatever the desktop
// shows; while this is true it follows the desktop's light or dark setting
// (GNOME's color-scheme, else a GTK theme whose name says "dark": lnxdc.cpp),
// and systemAppearanceChanged is sent when that changes. False by default,
// so that existing stacks read what they always did. macOS and Windows
// follow their systems already, so it changes nothing there. When setting
// it changes the systemAppearance, scripts are told as for a switch.
void MCInterfaceGetUseDesktopAppearance(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_windows . use_desktop_appearance;
}

void MCInterfaceSetUseDesktopAppearance(MCExecContext& ctxt, bool p_value)
{
	if (p_value == s_windows . use_desktop_appearance)
		return;
	
	MCSystemAppearance t_before, t_after;
	MCscreen->getsystemappearance(t_before);
	s_windows . use_desktop_appearance = p_value;
	MCscreen->getsystemappearance(t_after);
	
	if (t_before != t_after && MCdefaultstackptr . IsValid())
		MCscreen -> delaymessage(MCdefaultstackptr -> getcurcard(), MCM_system_appearance_changed);
}

void MCInterfaceGetSelectionHandleColor(MCExecContext& ctxt, MCInterfaceNamedColor& r_color)
{
	get_interface_color(s_system_colors . selection_handle_color, s_settings . selection_handle_color_name, r_color);
}

void MCInterfaceSetSelectionHandleColor(MCExecContext& ctxt, const MCInterfaceNamedColor& p_color)
{
	set_interface_color(s_system_colors . selection_handle_color, s_settings . selection_handle_color_name, p_color);
	MCselected->redraw();
}

void MCInterfaceGetWindowBoundingRect(MCExecContext& ctxt, MCRectangle& r_value)
{
	r_value = s_windows . bounding_rect;
}

void MCInterfaceSetWindowBoundingRect(MCExecContext& ctxt, MCRectangle p_value)
{
	s_windows . bounding_rect = p_value;
}

void MCInterfaceChangeWindowBoundingRect(const MCRectangle& p_rect)
{
	s_windows . bounding_rect = p_rect;
}

void MCInterfaceGetJpegQuality(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_formats . jpeg_quality;
}

void MCInterfaceSetJpegQuality(MCExecContext& ctxt, uinteger_t p_value)
{
	s_formats . jpeg_quality = MCU_min(p_value, (uint4)100);
}

void MCInterfaceGetRelayerGroupedControls(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_controls . relayer_grouped_controls;
}

void MCInterfaceSetRelayerGroupedControls(MCExecContext& ctxt, bool p_value)
{
	MCInterfaceChangeRelayerGroupedControls(p_value);
}

void MCInterfaceChangeRelayerGroupedControls(bool p_value)
{
	s_controls . relayer_grouped_controls = p_value;
}

void MCInterfaceChangeUnderlineHyperTalkGroups(bool p_value)
{
	s_controls . underline_hypertalk_groups = p_value;
}

void MCInterfaceChangeUnderlineLinks(bool p_value)
{
	s_links . underline = p_value;
}

////////////////////////////////////////////////////////////////////////////////

void MCInterfaceSetBrush(MCExecContext& ctxt, Properties p_which, uinteger_t p_value)
{
	uint4 t_newbrush = p_value;
	if (t_newbrush <= (PI_PATTERNS-PI_BRUSHES))
		t_newbrush += PI_BRUSHES;

	// MW-2009-02-02: [[ Improved image search ]]
	// Search for the appropriate image object using the standard method - note
	// here we use the object attached to the execution context rather than the
	// 'parent' - this ensures that the search follows the use of behavior.
	MCImage *newim;
	newim = ctxt . GetObject() -> resolveimageid(t_newbrush);

	if (newim == NULL)
	{
		ctxt . LegacyThrow(EE_PROPERTY_BRUSHNOIMAGE);
		return;
	}

	switch (p_which)
	{
	case P_BRUSH:
		s_settings . brush = t_newbrush;
		break;
	case P_ERASER:
		s_settings . eraser = t_newbrush;
		break;
	case P_SPRAY:
		s_settings . spray = t_newbrush;
		break;
	default:
		break;
	}

	newim->createbrush(p_which);
	ctxt . GetObject() -> getstack() -> resetcursor(True);
}

void MCInterfaceGetBrush(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_settings . brush > PI_BRUSHES && s_settings . brush <= PI_PATTERNS ? s_settings . brush - PI_BRUSHES : s_settings . brush;
}

void MCInterfaceSetBrush(MCExecContext& ctxt, uinteger_t p_value)
{
	MCInterfaceSetBrush(ctxt, P_BRUSH, p_value);
}

void MCInterfaceGetEraser(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_settings . eraser > PI_BRUSHES && s_settings . eraser <= PI_PATTERNS ? s_settings . eraser - PI_BRUSHES : s_settings . eraser;
}

void MCInterfaceSetEraser(MCExecContext& ctxt, uinteger_t p_value)
{
	MCInterfaceSetBrush(ctxt, P_ERASER, p_value);
}

void MCInterfaceGetSpray(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_settings . spray > PI_BRUSHES && s_settings . spray <= PI_PATTERNS ? s_settings . spray - PI_BRUSHES : s_settings . spray;
}

void MCInterfaceSetSpray(MCExecContext& ctxt, uinteger_t p_value)
{
	MCInterfaceSetBrush(ctxt, P_SPRAY, p_value);
}

void MCInterfaceGetCentered(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_paint_tools . centered;
}

void MCInterfaceSetCentered(MCExecContext& ctxt, bool p_value)
{
	s_paint_tools . centered = p_value;
}

void MCInterfaceGetGrid(MCExecContext& ctxt, bool& r_value)
{
	r_value = s_paint_tools . grid;
}

void MCInterfaceSetGrid(MCExecContext& ctxt, bool p_value)
{
	s_paint_tools . grid = p_value;
}

void MCInterfaceGetGridSize(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_paint_tools . grid_size;
}

void MCInterfaceSetGridSize(MCExecContext& ctxt, uinteger_t p_value)
{
	s_paint_tools . grid_size = MCU_max(p_value, (uint4)1);
}

void MCInterfaceGetSlices(MCExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_paint_tools . slices;
}

void MCInterfaceSetSlices(MCExecContext& ctxt, uinteger_t p_value)
{
	s_paint_tools . slices = p_value < 2 ? 2 : p_value;
}

void MCInterfaceGetBeepLoudness(MCExecContext& ctxt, integer_t& r_value)
{
	MCscreen -> getbeep(P_BEEP_LOUDNESS, r_value);
}

void MCInterfaceSetBeepLoudness(MCExecContext& ctxt, integer_t p_value)
{
	MCscreen -> setbeep(P_BEEP_LOUDNESS, p_value);
}

void MCInterfaceGetBeepPitch(MCExecContext& ctxt, integer_t& r_value)
{
	MCscreen -> getbeep(P_BEEP_PITCH, r_value);
}

void MCInterfaceSetBeepPitch(MCExecContext& ctxt, integer_t p_value)
{
	MCscreen -> setbeep(P_BEEP_PITCH, p_value);
}

void MCInterfaceGetBeepDuration(MCExecContext& ctxt, integer_t& r_value)
{
	MCscreen -> getbeep(P_BEEP_DURATION, r_value);
}

void MCInterfaceSetBeepDuration(MCExecContext& ctxt, integer_t p_value)
{
	MCscreen -> setbeep(P_BEEP_DURATION, p_value);
}

void MCInterfaceGetBeepSound(MCExecContext& ctxt, MCStringRef& r_value)
{
	if (!MCscreen -> getbeepsound(r_value))
		r_value = MCValueRetain(kMCEmptyString);
}

void MCInterfaceSetBeepSound(MCExecContext& ctxt, MCStringRef p_value)
{
	if (MCscreen -> setbeepsound(p_value))
		return;

	ctxt . Throw();
}
void MCInterfaceGetTool(MCExecContext& ctxt, MCStringRef& r_value)
{
	MCStringFormat(r_value, "%s tool", MCtoolnames[MCToolsGetCurrent()]);
}

void MCInterfaceSetTool(MCExecContext& ctxt, MCStringRef p_value)
{
	MCToolsChoose(ctxt, p_value, T_UNDEFINED);
}

////////////////////////////////////////////////////////////////////////////////

void MCInterfaceGetScreenRect(MCExecContext& ctxt, bool p_working, bool p_effective, MCRectangle& r_value)
{
	// (Without windows there is no screen, and it is 0,0,0,0)
	MCDisplay t_display = MCscreen -> getdisplays(p_effective) . get_main();
	r_value = p_working ? t_display . workarea : t_display . viewport;
}

void MCInterfaceGetScreenRects(MCExecContext& ctxt, bool p_working, bool p_effective, MCStringRef& r_value)
{
	MCAutoListRef t_list;
	bool t_success = true;

	t_success = MCListCreateMutable('\n', &t_list);

	const MCDisplayList& t_displays = MCscreen->getdisplays(p_effective);

	for (uindex_t i = 0; t_success && i < t_displays . get_count(); i++)
	{
		MCAutoStringRef t_string;
		MCRectangle t_rect;

		t_rect = p_working ? t_displays[i].workarea : t_displays[i].viewport;
		t_success = MCStringFormat(&t_string, "%d,%d,%d,%d", t_rect.x, t_rect.y,
			t_rect.x + t_rect.width, t_rect.y + t_rect.height) &&
			MCListAppend(*t_list, *t_string);
	}

	if (t_success)
		t_success = MCListCopyAsString(*t_list, r_value);

	if (t_success)
		return;

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void MCInterfaceEvalHelpStackAsObject(MCExecContext& ctxt, MCObjectPtr& r_object)
{
    MCStack *t_stack;
    t_stack = MCdefaultstackptr->findstackname(MCM_help);
    
    if (t_stack != nil)
    {
        r_object . object = t_stack;
        r_object . part_id = 0;
		return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

void MCInterfaceEvalHomeStackAsObject(MCExecContext& ctxt, MCObjectPtr& r_object)
{
    MCStack *t_stack;
    t_stack = MCdispatcher -> gethome();
    
    if (t_stack != nil)
    {
        r_object . object = t_stack;
        r_object . part_id = 0;
		return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

void MCInterfaceEvalSelectedObjectAsObject(MCExecContext& ctxt, MCObjectPtr& r_object)
{
    MCObject *t_object;
    t_object = MCselected -> getfirst();
    
    if (t_object != nil)
    {
        r_object . object = t_object;
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

void MCInterfaceEvalTopStackAsObject(MCExecContext& ctxt, MCObjectPtr& r_object)
{
    if (MCtopstackptr)
    {
        r_object . object = MCtopstackptr;
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

void MCInterfaceEvalClickStackAsObject(MCExecContext& ctxt, MCObjectPtr& r_object)
{
    if (MCInputGetClickStack() != nil)
    {
        r_object . object = MCInputGetClickStack();
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

void MCInterfaceEvalMouseStackAsObject(MCExecContext& ctxt, MCObjectPtr& r_object)
{
    if (MCInputGetMouseStack() != nil)
    {
        r_object . object = MCInputGetMouseStack();
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

void MCInterfaceEvalClickFieldAsObject(MCExecContext& ctxt, MCObjectPtr& r_object)
{
    if (MCField *t_field = MCField::getclicked())
    {
        r_object . object = t_field;
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

void MCInterfaceEvalSelectedFieldAsObject(MCExecContext& ctxt, MCObjectPtr& r_object)
{
    if (MCField *t_field = MCField::getactive())
    {
        r_object . object = t_field;
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}
void MCInterfaceEvalSelectedImageAsObject(MCExecContext& ctxt, MCObjectPtr& r_object)
{
    if (MCImage *t_image = MCImage::getactive())
    {
        r_object . object = t_image;
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}
void MCInterfaceEvalFoundFieldAsObject(MCExecContext& ctxt, MCObjectPtr& r_object)
{
    if (MCField *t_field = MCField::getfound())
    {
        r_object . object = t_field;
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

void MCInterfaceEvalMouseControlAsObject(MCExecContext& ctxt, MCObjectPtr& r_object)
{
    // OK-2009-01-19: Refactored to ensure behaviour is the same as the mouseControl.
    if (MCInputGetMouseStack() != nil)
    {
        r_object . object = MCInputGetMouseStack()->getcard()->getmousecontrol();
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

void MCInterfaceEvalFocusedObjectAsObject(MCExecContext& ctxt, MCObjectPtr& r_object)
{
    MCObject *t_object;
    t_object = MCdefaultstackptr->getcard()->getkfocused();
    
    if (t_object == nil)
        t_object = MCdefaultstackptr->getcard();
    
    if (t_object != nil)
    {
        r_object . object = t_object;
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

MCStack *MCInterfaceTryToEvalStackFromString(MCStringRef p_data)
{
    MCAutoStringRefAsNativeChars t_native_string;
    const char_t* t_string = nullptr;
    uindex_t t_length = 0;
    if (!t_native_string.Lock(p_data, t_string, t_length))
        return nullptr;
 
    MCStack *t_stack = nullptr;
    IO_handle stream = MCS_fakeopen(t_string, t_length);
    /* UNCHECKED */ MCdispatcher->readfile(nullptr, nullptr, stream, t_stack);
    MCS_close(stream);
    
    return t_stack;
}
                                           
void MCInterfaceEvalBinaryStackAsObject(MCExecContext& ctxt, MCStringRef p_data, MCObjectPtr& r_object)
{
    MCStack *t_stack;
    t_stack = MCInterfaceTryToEvalStackFromString(p_data);
    
    if (t_stack != nil)
    {
        r_object . object = t_stack;
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOSTACK);
}

void MCInterfaceEvalDefaultStackAsObject(MCExecContext& ctxt, MCObjectPtr& r_object)
{
    if (MCdefaultstackptr)
    {
        r_object . object = MCdefaultstackptr;
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOSTACK);
}

void MCInterfaceEvalStackOfStackByName(MCExecContext& ctxt, MCObjectPtr p_parent, MCNameRef p_name, MCObjectPtr& r_stack)
{
    MCStack *t_stack;
    t_stack = static_cast<MCStack *>(p_parent . object) -> findstackname(p_name);
    if (t_stack != nil)
    {
        r_stack . object = t_stack;
        r_stack . part_id = p_parent . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOSTACK);
}

void MCInterfaceEvalStackOfStackById(MCExecContext& ctxt, MCObjectPtr p_parent, uinteger_t p_id, MCObjectPtr& r_stack)
{
    MCStack *t_stack;
    t_stack = static_cast<MCStack *>(p_parent . object) -> findstackid(p_id);
    
    if (t_stack != nil)
    {
        r_stack . object = t_stack;
        r_stack . part_id = p_parent . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOSTACK);
}

bool MCInterfaceStringCouldBeStack(MCStringRef p_string)
{
    // Check if it could be a binary stack
    uindex_t t_offset;
    if (MCStringFirstIndexOf(p_string,
                             MCSTR(kMCStackFileMetaCardSignature), 0,
                             kMCCompareExact, t_offset) ||
        (MCStringGetLength(p_string) > 8 &&
         MCStringBeginsWithCString(p_string, (const char_t *)"REVO",
                                  kMCCompareExact)))
        return true;

    //Here we check whether it is very likely that the string is a UTF-8
    //encoded script-only stack and not a name. Any UTF-8 encoded script-only
    //stack with BOM will start with 'BOMscript "'. - i.e. have the 3 byte
    //BOM prefix and then 'script "'.
    const char_t k_utf8bom[] = { 0xEF, 0xBB, 0xBF, 's', 'c', 'r', 'i', 'p',
                                 't', ' ', '"', 0x00 };
    if (MCStringGetLength(p_string) > 12 &&
        MCStringBeginsWithCString(p_string, k_utf8bom, kMCCompareExact))
        return true;

    // Check if it could be a script-only stack without BOM
    MCScriptPoint sp(p_string);
    // Parse 'script' token.
    if (sp . skip_token(SP_FACTOR, TT_PROPERTY, P_SCRIPT) != PS_NORMAL)
        return false;
    
    // Parse <string> token.
    Symbol_type t_type;
    if (sp . next(t_type) != PS_NORMAL || t_type != ST_LIT)
        return false;
            
    // Parse end of line.
    Parse_stat t_stat = sp . next(t_type);
    return (t_stat == PS_EOL || t_stat == PS_EOF);
}

void MCInterfaceEvalStackByValue(MCExecContext& ctxt, MCValueRef p_value, MCObjectPtr& r_stack)
{
    if (MCInterfaceStringCouldBeStack((MCStringRef)p_value))
    {
        MCInterfaceEvalBinaryStackAsObject(ctxt, (MCStringRef)p_value, r_stack);
        return;
    }
    
    MCStack *t_stack;
    
    integer_t t_id;                            
    if (MCU_stoi4((MCStringRef)p_value, t_id))
    {
        t_stack = MCdefaultstackptr -> findstackid(t_id);
        if (t_stack != nil)
        {
            r_stack . object = t_stack;
            r_stack . part_id = 0;
            return;
        }
    }
    
	t_stack = MCdefaultstackptr -> findstackname((MCNameRef)p_value);
	if (t_stack != nil)
    {
        r_stack . object = t_stack;
        r_stack . part_id = 0;
        return;
    }

    MCEngineEvalValueAsObject(ctxt, p_value, r_stack);
}

void MCInterfaceEvalSubstackOfStackByName(MCExecContext& ctxt, MCObjectPtr p_parent, MCNameRef p_name, MCObjectPtr& r_stack)
{
    MCStack *t_stack;
	t_stack = static_cast<MCStack *>(p_parent . object) -> findsubstackname(p_name);
    if (t_stack != nil)
    {
        r_stack . object = t_stack;
        r_stack . part_id = p_parent . part_id;
        return;
    }

    ctxt . LegacyThrow(EE_CHUNK_NOSTACK);
}

void MCInterfaceEvalSubstackOfStackById(MCExecContext& ctxt, MCObjectPtr p_parent, uinteger_t p_id, MCObjectPtr& r_stack)
{
    MCStack *t_stack;
    t_stack = static_cast<MCStack *>(p_parent . object) -> findsubstackid(p_id);
    
    if (t_stack != nil)
    {
        r_stack . object = t_stack;
        r_stack . part_id = p_parent . part_id;
        return;
    }

    ctxt . LegacyThrow(EE_CHUNK_NOSTACK);
}

void MCInterfaceEvalAudioClipOfStackByOrdinal(MCExecContext& ctxt, MCObjectPtr p_stack, uinteger_t p_ordinal_type, MCObjectPtr& r_clip)
{
    MCObject *t_clip;
    t_clip = static_cast<MCStack *>(p_stack . object) -> getAV((Chunk_term)p_ordinal_type, kMCEmptyString, CT_AUDIO_CLIP);
    
    if (t_clip != nil)
    {
        r_clip . object = t_clip;
        r_clip . part_id = p_stack . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOOBJECT);
}

void MCInterfaceEvalAudioClipOfStackById(MCExecContext& ctxt, MCObjectPtr p_stack, uinteger_t p_id, MCObjectPtr& r_clip)
{
    MCObject *t_clip;
    MCStack *t_stack;
    
    t_stack = static_cast<MCStack *>(p_stack . object);
    t_clip = t_stack -> getAVid(CT_AUDIO_CLIP, p_id);
    
    // AL-2014-10-21: [[ Bug 13738 ]] Search for audio clip by id if it wasn't attached to the current stack
    if (t_clip == nil)
        t_clip = t_stack -> getobjid(CT_AUDIO_CLIP, p_id);
    
    if (t_clip != nil)
    {
        r_clip . object = t_clip;
        r_clip . part_id = p_stack . part_id;
        return;
    }
    
    
    
    ctxt . LegacyThrow(EE_CHUNK_NOOBJECT);
}

void MCInterfaceEvalAudioClipOfStackByName(MCExecContext& ctxt, MCObjectPtr p_stack, MCNameRef p_name, MCObjectPtr& r_clip)
{
    MCObject *t_clip;
    t_clip = nil;
    
    MCAudioClip *t_playing;
    t_playing = MCAudioClip::getplaying();
    if (!static_cast<MCStack *>(p_stack . object) -> getAVname(CT_AUDIO_CLIP, p_name, t_clip) &&
        (t_playing != nil && t_playing -> hasname(p_name)))
            t_clip = t_playing;
    
    if (t_clip != nil)
    {
        r_clip . object = t_clip;
        r_clip . part_id = p_stack . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOOBJECT);
}

void MCInterfaceEvalVideoClipOfStackByOrdinal(MCExecContext& ctxt, MCObjectPtr p_stack, uinteger_t p_ordinal_type, MCObjectPtr& r_clip)
{
    MCObject *t_clip;
    t_clip = static_cast<MCStack *>(p_stack . object) -> getAV((Chunk_term)p_ordinal_type, kMCEmptyString, CT_VIDEO_CLIP);
    
    if (t_clip != nil)
    {
        r_clip . object = t_clip;
        r_clip . part_id = p_stack . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOOBJECT);
}

void MCInterfaceEvalVideoClipOfStackById(MCExecContext& ctxt, MCObjectPtr p_stack, uinteger_t p_id, MCObjectPtr& r_clip)
{
    MCObject *t_clip;
    MCStack *t_stack;
    
    t_stack = static_cast<MCStack *>(p_stack . object);
    t_clip = t_stack -> getAVid(CT_VIDEO_CLIP, p_id);
    
    // AL-2014-10-21: [[ Bug 13738 ]] Search for video clip by id if it wasn't attached to the current stack
    if (t_clip == nil)
        t_clip = t_stack -> getobjid(CT_VIDEO_CLIP, p_id);
    
    if (t_clip != nil)
    {
        r_clip . object = t_clip;
        r_clip . part_id = p_stack . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOOBJECT);
}

void MCInterfaceEvalVideoClipOfStackByName(MCExecContext& ctxt, MCObjectPtr p_stack, MCNameRef p_name, MCObjectPtr& r_clip)
{
    MCObject *t_clip;
    // AL-2014-05-27: [[ Bug 12517 ]] Set t_clip to nil otherwise it causes crash
    t_clip = nil;
    
    if (!static_cast<MCStack *>(p_stack . object) -> getAVname(CT_VIDEO_CLIP, p_name, t_clip))
    {
        IO_cleanprocesses();
        t_clip = MCPlayer::FindPlayerByName(p_name);
    }
    
    if (t_clip != nil)
    {
        r_clip . object = t_clip;
        r_clip . part_id = p_stack . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOOBJECT);
}

void MCInterfaceEvalBackgroundOfStackByOrdinal(MCExecContext& ctxt, MCObjectPtr p_stack, Chunk_term p_ordinal_type, MCObjectPtr& r_bg)
{
    MCGroup *t_background;
    t_background = static_cast<MCStack *>(p_stack . object) -> getbackgroundbyordinal(p_ordinal_type);
    
    if (t_background != nil)
    {
        r_bg . object = t_background;
        r_bg . part_id = p_stack . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOBACKGROUND);
}

void MCInterfaceEvalBackgroundOfStackById(MCExecContext& ctxt, MCObjectPtr p_stack, uinteger_t p_id, MCObjectPtr& r_bg)
{
    MCGroup *t_background;
    t_background =  static_cast<MCStack *>(p_stack . object) -> getbackgroundbyid(p_id);
    
    if (t_background != nil)
    {
        r_bg . object = t_background;
        r_bg . part_id = p_stack . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOBACKGROUND);
}

void MCInterfaceEvalBackgroundOfStackByName(MCExecContext& ctxt, MCObjectPtr p_stack, MCNameRef p_name, MCObjectPtr& r_bg)
{
    MCGroup *t_background;
    t_background = static_cast<MCStack *>(p_stack . object) -> getbackgroundbyname(p_name);
    
    if (t_background != nil)
    {
        r_bg . object = t_background;
        r_bg . part_id = p_stack . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOBACKGROUND);
}

void MCInterfaceEvalStackWithBackgroundByOrdinal(MCExecContext& ctxt, MCObjectPtr p_stack, Chunk_term p_ordinal_type, MCObjectPtr& r_stack)
{
    MCGroup *t_background;
    MCStack *t_stack;
    t_stack =  static_cast<MCStack *>(p_stack . object);
    t_background = t_stack -> getbackgroundbyordinal(p_ordinal_type);
    
    if (t_background != nil)
    {
        t_stack -> setbackground(t_background);
        r_stack . object = t_stack;
        r_stack . part_id = p_stack . part_id;
    }
}

void MCInterfaceEvalStackWithBackgroundById(MCExecContext& ctxt, MCObjectPtr p_stack, uinteger_t p_id, MCObjectPtr& r_stack)
{
    MCGroup *t_background;
    MCStack *t_stack;
    t_stack =  static_cast<MCStack *>(p_stack . object);
    t_background = t_stack -> getbackgroundbyid(p_id);
    
    if (t_background != nil)
    {
        t_stack -> setbackground(t_background);
        r_stack . object = t_stack;
        r_stack . part_id = p_stack . part_id;
    }
}

void MCInterfaceEvalStackWithBackgroundByName(MCExecContext& ctxt, MCObjectPtr p_stack, MCNameRef p_name, MCObjectPtr& r_stack)
{
    MCGroup *t_background;
    MCStack *t_stack;
    t_stack =  static_cast<MCStack *>(p_stack . object);
    t_background = t_stack -> getbackgroundbyname(p_name);
    
    if (t_background != nil)
    {
        t_stack -> setbackground(t_background);
        r_stack . object = t_stack;
        r_stack . part_id = p_stack . part_id;
    }
}

void MCInterfaceEvalCardOfStackByOrdinal(MCExecContext& ctxt, MCObjectPtr p_stack, bool p_marked, Chunk_term p_ordinal_type, MCObjectPtr& r_card)
{
    MCCard *t_card;
    
    if (p_ordinal_type == CT_RECENT)
        t_card = MCRecentCardsGetPrevious();
    else
    {
        MCStack *t_stack;
        t_stack = static_cast<MCStack *>(p_stack . object);
        if (p_marked)
            t_stack -> setmark();
        t_card = t_stack -> getchild(p_ordinal_type, kMCEmptyString, CT_CARD);
        t_stack -> clearmark();
    }
    
    if (t_card != nil)
    {
        r_card . object = t_card;
        r_card . part_id = t_card -> getid();
        return;
    }

    ctxt . LegacyThrow(EE_CHUNK_NOCARD);
}

void MCInterfaceEvalThisCardOfStack(MCExecContext& ctxt, MCObjectPtr p_stack, MCObjectPtr& r_card)
{
    // if a target object has been evaluated, then this method should not be called.
    // Since this is run-time information, instead we call the method but return the
    // previously evaluated object.
    if (p_stack . object -> gettype() == CT_CARD || p_stack . object -> gettype() == CT_GROUP)
    {
        r_card . object = p_stack . object;
        r_card . part_id = p_stack . part_id;
        return;
    }
    
    MCInterfaceEvalCardOfStackByOrdinal(ctxt, p_stack, false, CT_THIS, r_card);
}

void MCInterfaceEvalCardOfStackById(MCExecContext& ctxt, MCObjectPtr p_stack, bool p_marked, uinteger_t p_id, MCObjectPtr& r_card)
{
    MCCard *t_card;
    MCStack *t_stack;
    t_stack = static_cast<MCStack *>(p_stack . object);
    
    if (p_marked)
        t_stack -> setmark();
    t_card = t_stack -> getchildbyid(p_id);
    t_stack -> clearmark();
    
    if (t_card != nil)
    {
        r_card . object = t_card;
        r_card . part_id = t_card -> getid();
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOCARD);
}

void MCInterfaceEvalCardOfStackByName(MCExecContext& ctxt, MCObjectPtr p_stack, bool p_marked, MCNameRef p_name, MCObjectPtr& r_card)
{
    if (MCStringIsEqualToCString(MCNameGetString(p_name), "window", kMCCompareExact))
    {
        MCInterfaceEvalThisCardOfStack(ctxt, p_stack, r_card);
        return;
    }
    
    MCCard *t_card;
    MCStack *t_stack;
    t_stack = static_cast<MCStack *>(p_stack . object);
    
    if (p_marked)
        t_stack -> setmark();
    t_card = t_stack -> getchildbyname(p_name);
    t_stack -> clearmark();
    
    if (t_card != nil)
    {
        r_card . object = t_card;
        r_card . part_id = t_card -> getid();
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOCARD);
}

void MCInterfaceEvalCardOfBackgroundByOrdinal(MCExecContext& ctxt, MCObjectPtr p_stack_with_background, bool p_marked, Chunk_term p_ordinal_type, MCObjectPtr& r_card)
{
    MCCard *t_card;
    t_card = nil;
    
    if (p_ordinal_type == CT_RECENT)
        t_card = MCRecentCardsGetPrevious();
    else
    {
        MCStack *t_stack;
        t_stack = static_cast<MCStack *>(p_stack_with_background . object);
        
        if (t_stack != nil)
        {
            MCObjectPtr t_objptr;
            t_objptr . object = t_stack;
            t_objptr . part_id = 0;
            MCInterfaceEvalCardOfStackByOrdinal(ctxt, t_objptr, p_marked, p_ordinal_type, r_card);
            t_stack -> clearbackground();
            return;
        }
    }
    
    if (t_card != nil)
    {
        r_card . object = t_card;
        r_card . part_id = t_card -> getid();
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOCARD);
}

void MCInterfaceEvalCardOfBackgroundById(MCExecContext& ctxt, MCObjectPtr p_stack_with_background, bool p_marked, uinteger_t p_id, MCObjectPtr& r_card)
{
    MCStack *t_stack;
    t_stack = static_cast<MCStack *>(p_stack_with_background . object);
    
    if (t_stack != nil)
    {
        MCObjectPtr t_objptr;
        t_objptr . object = t_stack;
        t_objptr . part_id = 0;
        MCInterfaceEvalCardOfStackById(ctxt, t_objptr, p_marked, p_id, r_card);
        t_stack -> clearbackground();
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOCARD);
}

void MCInterfaceEvalCardOfBackgroundByName(MCExecContext& ctxt, MCObjectPtr p_stack_with_background, bool p_marked, MCNameRef p_name, MCObjectPtr& r_card)
{
    MCStack *t_stack;
    t_stack = static_cast<MCStack *>(p_stack_with_background . object);
    
    if (t_stack != nil)
    {
        MCObjectPtr t_objptr;
        t_objptr . object = t_stack;
        t_objptr . part_id = 0;
        MCInterfaceEvalCardOfStackByName(ctxt, t_objptr, p_marked, p_name, r_card);
        t_stack -> clearbackground();
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOCARD);
}

void MCInterfaceEvalGroupOfCardByOrdinal(MCExecContext& ctxt, MCObjectPtr p_card, Chunk_term p_parent_type, Chunk_term p_ordinal_type, MCObjectPtr& r_group)
{
    MCControl *t_group;
    t_group = static_cast<MCCard *>(p_card . object) -> getchildbyordinal(p_ordinal_type, CT_GROUP, p_parent_type);
    
    if (t_group != nil)
    {
        r_group . object = t_group;
        r_group . part_id = p_card . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOBACKGROUND);
}

void MCInterfaceEvalGroupOfCardById(MCExecContext& ctxt, MCObjectPtr p_card, Chunk_term p_parent_type, uinteger_t p_id, MCObjectPtr& r_group)
{
    MCControl *t_group;
    t_group = static_cast<MCCard *>(p_card . object) -> getchildbyid(p_id, CT_GROUP, p_parent_type);
    
    if (t_group != nil)
    {
        r_group . object = t_group;
        r_group . part_id = p_card . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOBACKGROUND);
}


void MCInterfaceEvalGroupOfCardByName(MCExecContext& ctxt, MCObjectPtr p_card, Chunk_term p_parent_type, MCNameRef p_name, MCObjectPtr& r_group)
{
    MCControl *t_group;
    t_group = static_cast<MCCard *>(p_card . object) -> getchildbyname(p_name, CT_GROUP, p_parent_type);
    
    if (t_group != nil)
    {
        r_group . object = t_group;
        r_group . part_id = p_card . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOBACKGROUND);
}

void MCInterfaceEvalGroupOfCardOrStackById(MCExecContext& ctxt, MCObjectPtr p_card, Chunk_term p_parent_type, uinteger_t p_id, MCObjectPtr& r_group)
{
    MCControl *t_group;
    uinteger_t t_part_id;
    MCCard *t_card;
    t_card = static_cast<MCCard *>(p_card . object);
    
    t_group = t_card -> getchildbyid(p_id, CT_GROUP, p_parent_type);
    
    if (t_group == nil)
    {
        MCStack *t_stack;
        t_stack = t_card -> getstack();
        if (t_stack != nil)
            t_group = t_stack -> getcontrolid(CT_GROUP, p_id, true);
        
        t_part_id = 0;
    }
    else
        t_part_id = t_card -> getid();
    
    
    if (t_group != nil)
    {
        r_group . object = t_group;
        r_group . part_id = t_part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOBACKGROUND);
}

// OXT-Beyond: the group in which another one is looked for. For "last group of
//   card 99" it is the stack that comes here, when there is no such card. That was
//   taken for a group, and the engine crashed, or it found a group of another card.
static MCGroup *MCInterfaceGetParentGroup(MCObjectPtr p_group)
{
    if (p_group . object -> gettype() != CT_GROUP)
        return nil;
    
    return static_cast<MCGroup *>(p_group . object);
}

void MCInterfaceEvalGroupOfGroupByOrdinal(MCExecContext& ctxt, MCObjectPtr p_group, Chunk_term p_ordinal_type, MCObjectPtr& r_group)
{
    MCGroup *t_parent;
    t_parent = MCInterfaceGetParentGroup(p_group);
    
    MCControl *t_group;
    t_group = t_parent != nil ? t_parent -> getchildbyordinal(p_ordinal_type, CT_GROUP) : nil;
    
    if (t_group != nil)
    {
        r_group . object = t_group;
        r_group . part_id = p_group . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOBACKGROUND);
}

void MCInterfaceEvalGroupOfGroupById(MCExecContext& ctxt, MCObjectPtr p_group, uinteger_t p_id, MCObjectPtr& r_group)
{
    MCGroup *t_parent;
    t_parent = MCInterfaceGetParentGroup(p_group);
    
    MCControl *t_group;
    t_group = t_parent != nil ? t_parent -> getchildbyid(p_id, CT_GROUP) : nil;
    
    if (t_group != nil)
    {
        r_group . object = t_group;
        r_group . part_id = p_group . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOBACKGROUND);
}

void MCInterfaceEvalGroupOfGroupByName(MCExecContext& ctxt, MCObjectPtr p_group, MCNameRef p_name, MCObjectPtr& r_group)
{
    MCGroup *t_parent;
    t_parent = MCInterfaceGetParentGroup(p_group);
    
    MCControl *t_group;
    t_group = t_parent != nil ? t_parent -> getchildbyname(p_name, CT_GROUP) : nil;
    
    if (t_group != nil)
    {
        r_group . object = t_group;
        r_group . part_id = p_group . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOBACKGROUND);
}

void MCInterfaceEvalMenubarAsObject(MCExecContext& ctxt, MCObjectPtr& r_menubar)
{
    MCGroup *t_menubar;
    t_menubar = MCMenusGetMenubarInUse();
    if (t_menubar != nil)
    {
        r_menubar . object = t_menubar;
        r_menubar . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOBACKGROUND);
}

void MCInterfaceEvalObjectOfGroupByOrdinal(MCExecContext& ctxt, MCObjectPtr p_group, Chunk_term p_object_type, Chunk_term p_ordinal_type, MCObjectPtr& r_object)
{
    MCObject *t_object;
    t_object = static_cast<MCGroup *>(p_group.  object) -> getchildbyordinal(p_ordinal_type, p_object_type);
    
    if (t_object != nil)
    {
        r_object . object = t_object;
        r_object . part_id = p_group . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOOBJECT);
}

void MCInterfaceEvalObjectOfGroupById(MCExecContext& ctxt, MCObjectPtr p_group, Chunk_term p_object_type, uinteger_t p_id, MCObjectPtr& r_object)
{
    MCObject *t_object;
    t_object = static_cast<MCGroup *>(p_group.  object) -> getchildbyid(p_id, p_object_type);
    
    if (t_object != nil)
    {
        r_object . object = t_object;
        r_object . part_id = p_group . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOOBJECT);
}

void MCInterfaceEvalObjectOfGroupByName(MCExecContext& ctxt, MCObjectPtr p_group, Chunk_term p_object_type, MCNameRef p_name, MCObjectPtr& r_object)
{
    MCObject *t_object;
    t_object = static_cast<MCGroup *>(p_group.  object) -> getchildbyname(p_name, p_object_type);
    
    if (t_object != nil)
    {
        r_object . object = t_object;
        r_object . part_id = p_group . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOOBJECT);
}

void MCInterfaceEvalObjectOfCardByOrdinal(MCExecContext& ctxt, MCObjectPtr p_card, Chunk_term p_object_type, Chunk_term p_parent_type, Chunk_term p_ordinal_type, MCObjectPtr& r_object)
{
    MCObject *t_object;
    t_object = static_cast<MCCard *>(p_card . object) -> getchildbyordinal(p_ordinal_type, p_object_type, p_parent_type);
    
    if (t_object != nil)
    {
        r_object . object = t_object;
        r_object . part_id = p_card . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOOBJECT);
}

void MCInterfaceEvalObjectOfCardById(MCExecContext& ctxt, MCObjectPtr p_card, Chunk_term p_object_type, Chunk_term p_parent_type, uinteger_t p_id, MCObjectPtr& r_object)
{
    MCObject *t_object;
    t_object = static_cast<MCCard *>(p_card . object) -> getchildbyid(p_id, p_object_type, p_parent_type);
    
    if (t_object != nil)
    {
        r_object . object = t_object;
        r_object . part_id = p_card . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOOBJECT);
}

void MCInterfaceEvalObjectOfCardOrStackById(MCExecContext& ctxt, MCObjectPtr p_card, Chunk_term p_object_type, Chunk_term p_parent_type, uinteger_t p_id, MCObjectPtr& r_object)
{
    MCObject *t_object;
    uinteger_t t_part_id;
    MCCard *t_card;
    t_card = static_cast<MCCard *>(p_card . object);
    
    t_object = t_card -> getchildbyid(p_id, p_object_type, p_parent_type);
    
    if (t_object == nil)
    {
        MCStack *t_stack;
        t_stack = t_card -> getstack();
        if (t_stack != nil)
            t_object = t_stack -> getcontrolid(p_object_type, p_id, true);
        
        t_part_id = 0;
    }
    else
        t_part_id = t_card -> getid();
    
    
    if (t_object != nil)
    {
        r_object . object = t_object;
        r_object . part_id = t_part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOOBJECT);
}

void MCInterfaceEvalObjectOfCardByName(MCExecContext& ctxt, MCObjectPtr p_card, Chunk_term p_object_type, Chunk_term p_parent_type, MCNameRef p_name, MCObjectPtr& r_object)
{
    MCObject *t_object;
    t_object = static_cast<MCCard *>(p_card . object) -> getchildbyname(p_name, p_object_type, p_parent_type);
    
    if (t_object != nil)
    {
        r_object . object = t_object;
        r_object . part_id = p_card . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOOBJECT);
}

void MCInterfaceEvalStackOfObject(MCExecContext& ctxt, MCObjectPtr p_object, MCObjectPtr& r_object)
{
    if (p_object . object -> gettype() == CT_STACK)
    {
        r_object . object = p_object . object;
        r_object . part_id = p_object . part_id;
        return;
    }
    
    MCCard *t_card;
    t_card = p_object . object -> getcard();
    
    r_object . object = t_card -> getstack();
    r_object . part_id = p_object . part_id;
}

void MCInterfaceEvalStackWithOptionalBackground(MCExecContext& ctxt, MCObjectPtr p_object, MCObjectPtr& r_object)
{
    if (p_object . object -> gettype() == CT_GROUP)
    {
        MCStack *sptr;
        MCGroup *bptr;
        bptr = static_cast<MCGroup *>(p_object . object);
        sptr = bptr -> getcard() -> getstack();
        sptr -> setbackground(bptr);
        r_object . object = sptr;
        r_object . part_id = p_object . part_id;
        return;
    }
    else if (p_object . object -> gettype() == CT_CARD)
    {
        r_object . object = p_object . object -> getstack();
        r_object . part_id = 0;
        return;
    }

    r_object . object = p_object . object;
    r_object . part_id = p_object . part_id;
}

////////////////////////////////////////////////////////////////////////////////

// The following are used by MCGo, and do not throw any errors. If the incoming object pointer is nil, they return nil.

void MCInterfaceEvalDefaultStackAsOptionalObject(MCExecContext& ctxt, MCObjectPtr& r_object)
{
    ctxt . SetTheResultToEmpty();
    r_object . object = MCdefaultstackptr;
    r_object . part_id = 0;
}

void MCInterfaceEvalHomeStackAsOptionalObject(MCExecContext& ctxt, MCObjectPtr& r_object)
{
    ctxt . SetTheResultToEmpty();
    r_object . object = MCdispatcher -> gethome();
    r_object . part_id = 0;
}

void MCInterfaceEvalHelpStackAsOptionalObject(MCExecContext& ctxt, MCObjectPtr& r_object)
{
    ctxt . SetTheResultToEmpty();
    r_object . object = MCdefaultstackptr->findstackname(MCM_help);
    r_object . part_id = 0;
}

void MCInterfaceEvalStackOfOptionalStackByName(MCExecContext& ctxt, MCNameRef p_name, MCObjectPtr p_parent, MCObjectPtr& r_stack)
{
    MCStack *t_stack;
    t_stack = nil;
    
    if (p_parent . object != nil)
    {
        t_stack = static_cast<MCStack *>(p_parent . object) -> findstackname(p_name);
    }
    
    r_stack . object = t_stack;
    r_stack . part_id = p_parent . part_id;
}

void MCInterfaceEvalStackOfOptionalStackById(MCExecContext& ctxt, MCObjectPtr p_parent, uinteger_t p_id, MCObjectPtr& r_stack)
{
    MCStack *t_stack;
    t_stack = nil;
    
    if (p_parent . object != nil)
        t_stack = static_cast<MCStack *>(p_parent . object) -> findstackid(p_id);
    
    r_stack . object = t_stack;
    r_stack . part_id = p_parent . part_id;
}

void MCInterfaceEvalSubstackOfOptionalStackByName(MCExecContext& ctxt, MCObjectPtr p_parent, MCNameRef p_name, MCObjectPtr& r_stack)
{
    MCStack *t_stack;
    t_stack = nil;
    
    if (p_parent . object != nil)
        t_stack = static_cast<MCStack *>(p_parent . object) -> findsubstackname(p_name);

    r_stack . object = t_stack;
    r_stack . part_id = p_parent . part_id;

}

void MCInterfaceEvalSubstackOfOptionalStackById(MCExecContext& ctxt, MCObjectPtr p_parent, uinteger_t p_id, MCObjectPtr& r_stack)
{
    MCStack *t_stack;
    t_stack = nil;
    
    if (p_parent . object != nil)
        t_stack = static_cast<MCStack *>(p_parent . object) -> findsubstackid(p_id);
    
    r_stack . object = t_stack;
    r_stack . part_id = p_parent . part_id;
    return;
}

void MCInterfaceEvalOptionalStackWithBackgroundByOrdinal(MCExecContext& ctxt, MCObjectPtr p_stack, Chunk_term p_ordinal_type, MCObjectPtr& r_stack)
{
    MCStack *t_stack;
    t_stack = nil;
    
    if (p_stack . object != nil)
    {
        MCGroup *t_background;
        
        t_stack = static_cast<MCStack *>(p_stack . object);
        t_background = t_stack -> getbackgroundbyordinal(p_ordinal_type);
        t_stack -> setbackground(t_background);
    }
    
    r_stack . object = t_stack;
    r_stack . part_id = p_stack . part_id;
}

void MCInterfaceEvalOptionalStackWithBackgroundById(MCExecContext& ctxt, MCObjectPtr p_stack, uinteger_t p_id, MCObjectPtr& r_stack)
{
    MCStack *t_stack;
    t_stack = nil;
    
    if (p_stack . object != nil)
    {
        MCGroup *t_background;
        
        t_stack = static_cast<MCStack *>(p_stack . object);
        t_background =  t_stack -> getbackgroundbyid(p_id);
        t_stack -> setbackground(t_background);
    }
    
    r_stack . object = t_stack;
    r_stack . part_id = p_stack . part_id;
}

void MCInterfaceEvalOptionalStackWithBackgroundByName(MCExecContext& ctxt, MCObjectPtr p_stack, MCNameRef p_name, MCObjectPtr& r_stack)
{
    MCStack *t_stack;
    t_stack = nil;
    
    if (p_stack . object != nil)
        t_stack = static_cast<MCStack *>(p_stack . object);
        
    r_stack . object = t_stack;
    r_stack . part_id = p_stack . part_id;
}

void MCInterfaceEvalCardOfOptionalStackByOrdinal(MCExecContext& ctxt, MCObjectPtr p_stack, bool p_marked, Chunk_term p_ordinal_type, MCObjectPtr& r_card)
{
    MCCard *t_card;
    t_card = nil;
    
    if (p_stack . object != nil)
    {
        if (p_ordinal_type == CT_RECENT)
            t_card = MCRecentCardsGetPrevious();
        else
        {
            MCStack *t_stack;
            t_stack = static_cast<MCStack *>(p_stack . object);
            if (p_marked)
                t_stack -> setmark();
            t_card = t_stack -> getchild(CT_ID, kMCEmptyString, p_ordinal_type);
            t_stack -> clearmark();
            t_stack -> clearbackground();
        }
    }
    
    r_card . object = t_card;
    r_card . part_id = t_card != nil ? t_card -> getid() : p_stack . part_id;
}

void MCInterfaceEvalThisCardOfOptionalStack(MCExecContext& ctxt, MCObjectPtr p_stack, MCObjectPtr& r_card)
{
    MCInterfaceEvalCardOfOptionalStackByOrdinal(ctxt, p_stack, false, CT_THIS, r_card);
}

void MCInterfaceEvalCardOfOptionalStackById(MCExecContext& ctxt, MCObjectPtr p_stack, bool p_marked, uinteger_t p_id, MCObjectPtr& r_card)
{
    MCCard *t_card;
    t_card = nil;
    
    if (p_stack . object != nil)
    {
        MCStack *t_stack;
        t_stack = static_cast<MCStack *>(p_stack . object);
        
        if (p_marked)
            t_stack -> setmark();
        t_card = t_stack -> getchildbyid(p_id);
        t_stack -> clearmark();
        t_stack -> clearbackground();
    }
    
    r_card . object = t_card;
    r_card . part_id = t_card != nil ? t_card -> getid() : p_stack . part_id;
}

void MCInterfaceEvalCardOfOptionalStackByName(MCExecContext& ctxt, MCObjectPtr p_stack, bool p_marked, MCNameRef p_name, MCObjectPtr& r_card)
{
    if (MCStringIsEqualToCString(MCNameGetString(p_name), "window", kMCCompareExact))
    {
        MCInterfaceEvalThisCardOfOptionalStack(ctxt, p_stack, r_card);
        return;
    }
    
    MCCard *t_card;
    t_card = nil;
    
    if (p_stack . object != nil)
    {
        MCStack *t_stack;
        t_stack = static_cast<MCStack *>(p_stack . object);
        
        if (p_marked)
            t_stack -> setmark();
        t_card = t_stack -> getchildbyname(p_name);
        t_stack -> clearmark();
        t_stack -> clearbackground();
    }

    r_card . object = t_card;
	if (t_card != nil)
		r_card . part_id = t_card -> getid();
	else
		r_card . part_id = p_stack . part_id;
}

void MCInterfaceMarkObject(MCExecContext& ctxt, MCObjectPtr p_object, Boolean wholechunk, MCMarkedText& r_mark)
{
    if (p_object . object -> gettype() == CT_FIELD || p_object . object -> gettype() == CT_BUTTON)
    {
        p_object . object -> getstringprop(ctxt, p_object . part_id, P_TEXT, False, (MCStringRef &)r_mark . text);
        
        r_mark . start = 0;
        r_mark . finish = MCStringGetLength((MCStringRef)r_mark . text);
        // SN-2014-09-03: [[ Bug 13314 ]] MCMarkedText::changed updated to store the number of chars appended
        r_mark . changed = 0;
    	return;
    }
    // AL-2014-08-04: [[ Bug 13081 ]] Prevent crash when evaluating non-container chunk
    r_mark . text = MCValueRetain(kMCEmptyString);
    r_mark . start = r_mark . finish = 0;
}

void MCInterfaceMarkContainer(MCExecContext& ctxt, MCObjectPtr p_container, Boolean wholechunk, MCMarkedText& r_mark)
{
    switch (p_container . object -> gettype())
    {
        case CT_FIELD:
        case CT_BUTTON:
            MCInterfaceMarkObject(ctxt, p_container, wholechunk, r_mark);
            return;
        case CT_IMAGE:
        case CT_AUDIO_CLIP:
        case CT_VIDEO_CLIP:
            p_container . object -> getstringprop(ctxt, p_container . part_id, P_TEXT, False, (MCStringRef &)r_mark . text);
            // (a clip has no text)
            if (ctxt . HasError())
                r_mark . text = MCValueRetain(kMCEmptyString);
            r_mark . start = 0;
            r_mark . finish = MCStringGetLength((MCStringRef)r_mark . text);
            return;
        default:
            break;
    }
    
    // AL-2014-08-04: [[ Bug 13081 ]] Prevent crash when evaluating non-container chunk
    r_mark . text = MCValueRetain(kMCEmptyString);
    r_mark . start = r_mark . finish = 0;
    ctxt . LegacyThrow(EE_CHUNK_OBJECTNOTCONTAINER);
}

void MCInterfaceMarkFunction(MCExecContext& ctxt, MCObjectPtr p_object, Functions p_function, bool p_whole_chunk, MCMarkedText& r_mark)
{
    if (p_object . object -> gettype() != CT_FIELD)
    {
        // AL-2014-08-04: [[ Bug 13081 ]] Prevent crash when evaluating non-container chunk
        r_mark . text = MCValueRetain(kMCEmptyString);
        return;
    }
    
    MCInterfaceMarkObject(ctxt, p_object, p_whole_chunk, r_mark);
    
    MCField *t_field;
    t_field = (MCField *)p_object . object;
    // MW-2012-12-13: [[ Bug 10592 ]] If wholechunk is False then we don't expand
    //   line chunks to include the CR at the end.
    
    findex_t start, end;
    start = r_mark . start;
    end = r_mark . finish;

	Boolean wholeline = True;
	Boolean wholeword = True;
	switch (p_function)
	{
        case F_CLICK_CHAR_CHUNK:
            wholeword = False;
        case F_CLICK_CHUNK:
        case F_CLICK_TEXT:
            wholeline = False;
        case F_CLICK_LINE:
            if (!t_field->locmark(wholeline, wholeword, True, True, p_whole_chunk, start, end))
                start = end = 0;
            break;
        case F_FOUND_CHUNK:
        case F_FOUND_TEXT:
            wholeline = False;
        case F_FOUND_LINE:
            if (!t_field->foundmark(wholeline, p_whole_chunk, start, end))
                start = end = 0;
            break;
        case F_SELECTED_CHUNK:
        case F_SELECTED_TEXT:
            wholeline = False;
        case F_SELECTED_LINE:
            if (!t_field->selectedmark(wholeline, start, end, False))
                start = end = 0;
            break;
        case F_MOUSE_CHAR_CHUNK:
            wholeword = False;
        case F_MOUSE_CHUNK:
        case F_MOUSE_TEXT:
            wholeline = False;
        case F_MOUSE_LINE:
            if (!t_field->locmark(wholeline, wholeword, False, True, p_whole_chunk, start, end))
                start = end = 0;
            break;
        case F_DROP_CHUNK:
            start = end = MCDragDropGetDropIndex();
            break;
        default:
            start = 0;
            end = t_field->getpgsize(NULL);
            break;
	}
    
    r_mark . start = start;
    r_mark . finish = end;
}

void MCInterfaceEvalTextOfContainer(MCExecContext& ctxt, MCObjectPtr p_container, MCStringRef &r_text)
{
    switch (p_container . object -> gettype())
    {
        case CT_BUTTON:
        case CT_IMAGE:
        case CT_AUDIO_CLIP:
        case CT_VIDEO_CLIP:
            p_container . object -> getstringprop(ctxt, p_container . part_id, P_TEXT, False, r_text);
            return;
        default:
            ctxt . LegacyThrow(EE_CHUNK_OBJECTNOTCONTAINER);
    }
}

////////////////////////////////////////////////////////////////////////////////

void MCInterfaceExecMarkCard(MCExecContext& ctxt, MCObjectPtr t_object)
{
    t_object . object -> setboolprop(ctxt, t_object . part_id, P_MARKED, false, true);
}

void MCInterfaceExecUnmarkCard(MCExecContext& ctxt, MCObjectPtr t_object)
{
    t_object . object -> setboolprop(ctxt, t_object . part_id, P_MARKED, false, false);
}

void MCInterfaceExecMarkCardsConditional(MCExecContext& ctxt, MCExpression *p_where)
{
    MCdefaultstackptr -> mark(ctxt, p_where, true);
}

void MCInterfaceExecMarkAllCards(MCExecContext& ctxt)
{
    MCdefaultstackptr -> mark(ctxt, nil, true);
}

void MCInterfaceExecUnmarkCardsConditional(MCExecContext& ctxt, MCExpression *p_where)
{
    MCdefaultstackptr -> mark(ctxt, p_where, false);
}

void MCInterfaceExecUnmarkAllCards(MCExecContext& ctxt)
{
    MCdefaultstackptr -> mark(ctxt, nil, false);
}

void MCInterfaceExecMarkFind(MCExecContext& ctxt, Find_mode p_mode, MCStringRef p_needle, MCChunk *p_field)
{
    MCdefaultstackptr -> markfind(ctxt, p_mode, p_needle, p_field, true);
}

void MCInterfaceExecUnmarkFind(MCExecContext& ctxt, Find_mode p_mode, MCStringRef p_needle, MCChunk *p_field)
{
    MCdefaultstackptr -> markfind(ctxt, p_mode, p_needle, p_field, false);
}

////////////////////////////////////////////////////////////////////////////////

// The card of what a chunk has found. While a group is edited, the card that shows what
// is in it has the id of the card that was there before
static MCCard *MCInterfaceGetCardOf(const MCObjectPtr& p_object)
{
	MCStack *t_stack;
	t_stack = p_object . object -> getstack();
	MCCard *t_card;
	t_card = t_stack -> getcard(p_object . part_id);
	if (t_stack -> isediting() && t_card == t_stack -> getcurcard())
	{
		MCObject *t_owner;
		t_owner = p_object . object;
		while (t_owner != nil && t_owner -> gettype() >= CT_GROUP)
			t_owner = t_owner -> getparent();
		if (t_owner != nil && t_owner -> gettype() == CT_CARD && t_owner -> getid() == t_card -> getid())
			return static_cast<MCCard *>(t_owner);
	}
	return t_card;
}

// What a control is in, on a card. A group that several cards share has the card that
// shows it for its parent, or the stack, also when it is in another group
static MCObject *MCInterfaceGetOwnerOnCard(MCObject *p_control, MCCard *p_card)
{
	if (p_card -> getobjptrforcontrol(static_cast<MCControl *>(p_control)) != nil)
		return p_card;
	if (p_control -> gettype() == CT_GROUP && static_cast<MCGroup *>(p_control) -> isshared())
	{
		MCGroup *t_group;
		t_group = p_control -> getstack() -> getgroupwith(static_cast<MCControl *>(p_control));
		if (t_group != nil)
			return t_group;
	}
	return p_control -> getparent();
}

void MCInterfaceDoRelayer(MCExecContext& ctxt, int p_relation, MCObjectPtr p_source, MCObjectPtr p_target)
{
    // Fetch the card of the source.
	MCCard *t_card;
	t_card = MCInterfaceGetCardOf(p_source);
    
    
	// Ensure the source object is a control (group etc.). It has to be on
	// something, as a target that is a control has: a template object is not
	if (p_source . object -> gettype() < CT_GROUP || p_source . object -> getparent() == nil)
	{
		ctxt . LegacyThrow(EE_RELAYER_SOURCENOTCONTROL);
		return;
	}
    
	// If the relation is front or back, then ensure the target is a card or
	// group.
	if ((p_relation == RR_FRONT || p_relation == RR_BACK) &&
		(p_target . object -> gettype() != CT_CARD &&
		 (p_target . object -> gettype() != CT_GROUP || p_target . object -> getparent() == nil)))
	{
		ctxt . LegacyThrow(EE_RELAYER_TARGETNOTCONTAINER);
		return;
	}
    
	// If the relation is before or after, make sure the target is a control.
	if ((p_relation == RR_BEFORE || p_relation == RR_AFTER) &&
		(p_target . object -> gettype() < CT_GROUP || p_target . object -> getparent() == nil))
	{
		ctxt . LegacyThrow(EE_RELAYER_TARGETNOTCONTROL);
		return;
	}
    
	// Make sure source and target objects are on the same card.
	if (p_source . object -> getstack() != p_target . object -> getstack() ||
		t_card != MCInterfaceGetCardOf(p_target))
	{
		ctxt . LegacyThrow(EE_RELAYER_CARDNOTSAME);
		return;
	}
    
	// Next resolve everything in terms of before.
	MCObject *t_new_owner;
	MCControl *t_new_target;
	if (p_relation == RR_FRONT || p_relation == RR_BACK)
	{
		// The new owner is just the target.
		t_new_owner = p_target . object;
        
		if (t_new_owner -> gettype() == CT_CARD)
		{
			MCObjptr *t_ptrs;
			t_ptrs = static_cast<MCCard *>(t_new_owner) -> getobjptrs();
			if (t_ptrs != nil && p_relation == RR_BACK)
				t_new_target = t_ptrs -> getref();
			else
				t_new_target = nil;
		}
		else
		{
			MCControl *t_controls;
			t_controls = static_cast<MCGroup *>(t_new_owner) -> getcontrols();
			if (t_controls != nil && p_relation == RR_BACK)
				t_new_target = t_controls;
			else
				t_new_target = nil;
		}
	}
	else
	{
		// The new owner is the owner of the target.
		t_new_owner = MCInterfaceGetOwnerOnCard(p_target . object, t_card);
        
		if (t_new_owner -> gettype() == CT_CARD)
		{
			MCObjptr *t_target_objptr;
			t_target_objptr = t_card -> getobjptrforcontrol(static_cast<MCControl *>(p_target . object));
            
			MCObjptr *t_ptrs;
			t_ptrs = static_cast<MCCard *>(t_new_owner) -> getobjptrs();
			if (p_relation == RR_AFTER)
				t_new_target = t_target_objptr -> next() != t_ptrs ? t_target_objptr -> next() -> getref() : nil;
			else
				t_new_target = static_cast<MCControl *>(p_target . object);
		}
		else
		{
			MCControl *t_controls;
			t_controls = static_cast<MCGroup *>(t_new_owner) -> getcontrols();
			if (p_relation == RR_AFTER)
				t_new_target = p_target . object -> next() != t_controls ? static_cast<MCControl *>(p_target . object -> next()) : nil;
			else
				t_new_target = static_cast<MCControl *>(p_target . object);
		}
	}
    
	// At this point the operation is couched entirely in terms of new owner and
	// object that should follow this one - or nil if it should go at end of the
	// owner. We must now check that we aren't trying to put a control into a
	// descendent - i.e. that source is not the new owner, or an ancestor of it.
	if (t_new_owner -> getstack() -> isingroup(t_new_owner, p_source . object))
	{
		ctxt . LegacyThrow(EE_RELAYER_ILLEGALMOVE);
		return;
	}
    
	// Perform the relayering.
	bool t_success;
	t_success = true;
	MCObject *t_owner;
	t_owner = MCInterfaceGetOwnerOnCard(p_source . object, t_card);
	if (t_new_owner == t_owner)
	{
		t_new_owner -> relayercontrol(static_cast<MCControl *>(p_source . object), t_new_target);
        
		// MW-2013-04-29: [[ Bug 10861 ]] Make sure we trigger a property update as 'layer'
		//   is changing.
		p_source . object -> signallisteners(P_LAYER);
        
		if (t_card -> getstack() == MCInputGetMouseStack() && MCU_point_in_rect(p_source . object->getrect(), MCInputGetMouseX(), MCInputGetMouseY()))
			t_card -> mfocus(MCInputGetMouseX(), MCInputGetMouseY());
	}
	else
	{
		// As we call handlers that might invoke messages, we need to take
		// object handles here.
		MCObjectHandle t_source_handle, t_new_owner_handle, t_new_target_handle;
		t_source_handle = p_source . object -> GetHandle();
		t_new_owner_handle = t_new_owner -> GetHandle();
		t_new_target_handle = t_new_target != nil ? t_new_target : nil;

		// Make sure we remove focus from the control.
		// Note: Unlike KFOCUSED, the MFOCUSED flag is only set on the focused
		// control and its (control) ancestors *not* the card.
		MCObjectHandle t_kfocused_handle = nil;
		bool t_was_mfocused, t_was_kfocused;
		t_was_mfocused = t_source_handle -> getstate(CS_MFOCUSED) == True;
		t_was_kfocused = t_card -> getstate(CS_KFOCUSED) == True;
		if (t_was_mfocused)
			t_card -> munfocus();
		if (t_was_kfocused)
		{
			// keep note of which object had key focus before the relayering
			MCControl *t_kfocused = t_card->getkfocused();
			if (t_kfocused != nil)
				t_kfocused_handle = t_kfocused->GetHandle();
			t_card -> kunfocus();
		}
        
		// Check the source and new owner objects exist, and if we have a target object
		// that that exists and is still a child of new owner.
		if (t_source_handle.IsValid() &&
			t_new_owner_handle.IsValid() &&
		    (t_new_target == nil ||
		     (t_new_target_handle.IsValid() &&
		      MCInterfaceGetOwnerOnCard(t_new_target, t_card) == t_new_owner)))
		{
			t_owner = MCInterfaceGetOwnerOnCard(p_source . object, t_card);
			t_owner -> relayercontrol_remove(static_cast<MCControl *>(p_source . object));
			t_new_owner -> relayercontrol_insert(static_cast<MCControl *>(p_source . object), t_new_target);

			// (On a card that is not open, one of the two can be a group that the
			// open card shows as well)
			uint2 t_opened;
			for (t_opened = t_owner -> getopened(); t_opened < t_new_owner -> getopened(); t_opened++)
				p_source . object -> open();
			for (; t_opened > t_new_owner -> getopened(); t_opened--)
				p_source . object -> close();
			
			// MW-2013-04-29: [[ Bug 10861 ]] Make sure we trigger a property update as 'layer'
			//   is changing.
			p_source . object -> signallisteners(P_LAYER);
		}
		else
		{
			ctxt . LegacyThrow(EE_RELAYER_OBJECTSVANISHED);
			t_success = false;
		}
        
		if (t_was_kfocused && t_kfocused_handle.IsValid())
			t_card->kfocusset(static_cast<MCControl*>(t_kfocused_handle.Get()));
		if (t_was_mfocused)
			t_card -> mfocus(MCInputGetMouseX(), MCInputGetMouseY());
	}
    
	if (t_success)
        return;
    
    ctxt . Throw();
}

void MCInterfaceExecRelayer(MCExecContext& ctxt, int p_relation, MCObjectPtr p_source, uinteger_t p_layer)
{
    MCObjectPtr t_target;
    t_target . object = p_source . object -> getstack() -> getcard(p_source . part_id) -> getobjbylayer(p_layer);
    if (t_target . object == nil)
    {
        ctxt . LegacyThrow(EE_RELAYER_NOTARGET);
        return;
    }
    t_target. part_id = p_source . part_id;
    
    MCInterfaceDoRelayer(ctxt, p_relation, p_source, t_target);
}

void MCInterfaceExecRelayerRelativeToControl(MCExecContext& ctxt, int p_relation, MCObjectPtr p_source, MCObjectPtr p_target)
{
    MCInterfaceDoRelayer(ctxt, p_relation, p_source, p_target);
}

void MCInterfaceExecRelayerRelativeToOwner(MCExecContext& ctxt, int p_relation, MCObjectPtr p_source)
{
    MCObjectPtr t_target;
    t_target . object = p_source . object -> getparent();
    t_target . part_id = p_source . part_id;
    
    MCInterfaceDoRelayer(ctxt, p_relation, p_source, t_target);
}

void MCInterfaceExecResolveImageById(MCExecContext& ctxt, MCObject *p_object, uinteger_t p_id)
{
    MCImage *t_found_image;
    t_found_image = p_object -> resolveimageid(p_id);
    
    MCAutoStringRef t_long_id;
    
    if (t_found_image != nil)
    {
        
        t_found_image -> GetLongId(ctxt, 0, &t_long_id);
        if (!ctxt . HasError())
            ctxt . SetItToValue(*t_long_id);
    }
    else
        ctxt . SetItToEmpty();
}


void MCInterfaceExecResolveImageByName(MCExecContext& ctxt, MCObject *p_object, MCStringRef p_name)
{
    MCImage *t_found_image;
    t_found_image = p_object -> resolveimagename(p_name);
    
    MCAutoStringRef t_long_id;
    
    if (t_found_image != nil)
    {
        t_found_image -> GetLongId(ctxt, 0, &t_long_id);
        if (!ctxt . HasError())
            ctxt . SetItToValue(*t_long_id);
    }
    else
        ctxt . SetItToEmpty();
}

void MCInterfaceGetPixelScale(MCExecContext& ctxt, double &r_scale)
{
    // IM-2013-12-04: [[ PixelScale ]] Global property pixelScale returns the current pixel scale
    r_scale = MCResGetPixelScale();
}

void MCInterfaceSetPixelScale(MCExecContext& ctxt, double p_scale)
{
	// IM-2013-12-04: [[ PixelScale ]] Enable setting of pixelScale to override default system value
	// IM-2013-12-06: [[ PixelScale ]] Remove handling of empty pixelScale - should always have a numeric value
    if (p_scale <= 0)
    {
        ctxt . LegacyThrow(EE_PROPERTY_BADPIXELSCALE);
        return;
    }
    
    // IM-2014-01-30: [[ HiDPI ]] It is an error to set the pixelScale on platforms that do not support this
    if (!MCResPlatformCanSetPixelScale())
    {
        ctxt . LegacyThrow(EE_PROPERTY_PIXELSCALENOTSUPPORTED);
        return;
    }
    
    if (MCResGetUsePixelScaling())
        MCResSetPixelScale(p_scale);
}

void MCInterfaceGetSystemPixelScale(MCExecContext& ctxt, double &r_scale)
{
    // IM-2014-01-24: [[ HiDPI ]] systemPixelScale now returns the maximum scale on all displays
    r_scale = MCscreen->getdisplays() . get_largest_scale();
}

void MCInterfaceSetUsePixelScaling(MCExecContext& ctxt, bool p_setting)
{
    // IM-2014-01-30: [[ HiDPI ]] It is an error to set the usePixelScale on platforms that do not support this
    if (!MCResPlatformCanChangePixelScaling())
    {
        ctxt . LegacyThrow(EE_PROPERTY_USEPIXELSCALENOTSUPPORTED);
        return;
    }
    
    MCResSetUsePixelScaling(p_setting);
}

void MCInterfaceGetUsePixelScaling(MCExecContext& ctxt, bool& r_setting)
{
    r_setting = MCResGetUsePixelScaling();
}

void MCInterfaceGetScreenPixelScale(MCExecContext& ctxt, double& r_scale)
{
    double *t_scale;
    uindex_t t_count;
    MCResListScreenPixelScales(false, t_count, t_scale);
    r_scale = *t_scale;
	MCMemoryDeleteArray(t_scale);
}

void MCInterfaceGetScreenPixelScales(MCExecContext& ctxt, uindex_t& r_count, double*& r_scale)
{
    MCResListScreenPixelScales(true, r_count, r_scale);
}
