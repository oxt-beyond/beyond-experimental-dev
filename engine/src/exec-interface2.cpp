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
#include "oxtio.h"
#include "sysdefs.h"

#include "oxterror.h"
#include "globals.h"
#include "currentstacks.h"
#include "lockmessages.h"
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
#include "oxttheme.h"

#include "objptr.h"

#include "stackfileformat.h"

#include "exec-interface.h"
#include "interface-settings-change.h"
#include "resolution.h"

#include "scriptpt.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

enum OXTInterfaceBackdropType
{
	kOXTInterfaceBackdropTypeNone,
	kOXTInterfaceBackdropTypeColor,
	kOXTInterfaceBackdropTypePattern,
};

struct OXTInterfaceBackdrop
{
	OXTInterfaceBackdropType type;
	union
	{
		OXTInterfaceNamedColor named_color;
		uinteger_t pattern;
	};
};

static void OXTInterfaceBackdropParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTInterfaceBackdrop& r_backdrop)
{
	if (OXTValueIsEmpty(p_input) ||
		OXTStringIsEqualToCString(p_input, "none", kOXTCompareCaseless))
	{
		r_backdrop . type = kOXTInterfaceBackdropTypeNone;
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
			r_backdrop . type = kOXTInterfaceBackdropTypeNone;
		else
        {
			r_backdrop . type = kOXTInterfaceBackdropTypePattern;
            
            if (r_backdrop . pattern <= PI_END - PI_PATTERNS)
                r_backdrop . pattern += PI_PATTERNS;
        }

		return;
	}

	OXTInterfaceNamedColorParse(ctxt, p_input, r_backdrop . named_color);
	if (ctxt . HasError())
	{
		// Should EE_BACKDROP_BADVALUE (?)
		return;
	}

	r_backdrop . type = kOXTInterfaceBackdropTypeColor;
}

static void OXTInterfaceBackdropFormat(OXTExecContext& ctxt, const OXTInterfaceBackdrop& p_backdrop, OXTStringRef& r_output)
{
	switch(p_backdrop . type)
	{
	case kOXTInterfaceBackdropTypeNone:
		if (OXTStringCreateWithCString("none", r_output))
			return;
		break;
	case kOXTInterfaceBackdropTypeColor:
		OXTInterfaceNamedColorFormat(ctxt, p_backdrop . named_color, r_output);
		return;
	case kOXTInterfaceBackdropTypePattern:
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

static void OXTInterfaceBackdropInit(OXTExecContext& ctxt, OXTInterfaceBackdrop& r_backdrop)
{
	OXTMemoryClear(&r_backdrop, sizeof(OXTInterfaceBackdrop));
}

static void OXTInterfaceBackdropFree(OXTExecContext& ctxt, OXTInterfaceBackdrop& p_backdrop)
{
	if (p_backdrop . type == kOXTInterfaceBackdropTypeColor)
		OXTInterfaceNamedColorFree(ctxt, p_backdrop . named_color);
}

static void OXTInterfaceBackdropCopy(OXTExecContext& ctxt, const OXTInterfaceBackdrop& p_source, OXTInterfaceBackdrop& r_target)
{
	r_target . type = p_source . type;
	if (r_target . type == kOXTInterfaceBackdropTypePattern)
		r_target . pattern = p_source . pattern;
	else if (r_target . type == kOXTInterfaceBackdropTypeColor)
		OXTInterfaceNamedColorCopy(ctxt, p_source . named_color, r_target . named_color);
}

static bool OXTInterfaceBackdropIsEqualTo(const OXTInterfaceBackdrop& p_left, const OXTInterfaceBackdrop& p_right)
{
	if (p_left . type != p_right . type)
		return false;

	if (p_left . type == kOXTInterfaceBackdropTypeNone)
		return true;

	if (p_left . type == kOXTInterfaceBackdropTypePattern)
		return p_left . pattern == p_right . pattern;

	return OXTInterfaceNamedColorIsEqualTo(p_left . named_color, p_right . named_color);
}

static OXTExecCustomTypeInfo _kOXTInterfaceBackdropTypeInfo =
{
	"Interface.Backdrop",
	sizeof(OXTInterfaceBackdrop),
	(void *)OXTInterfaceBackdropParse,
	(void *)OXTInterfaceBackdropFormat,
	(void *)OXTInterfaceBackdropFree,
};

//////////

void OXTInterfaceStackFileVersionFormat(OXTExecContext& ctxt, const OXTInterfaceStackFileVersion& p_version, OXTStringRef& r_output)
{
	if (p_version . version % 100 == 0)
	{
		if (OXTStringFormat(r_output, "%d.%d", p_version . version / 1000, (p_version . version % 1000) / 100))
			return;
	}
	else
	{
		if (OXTStringFormat(r_output, "%d.%d.%d", p_version . version / 1000, (p_version . version % 1000) / 100, (p_version . version % 100) / 10))
			return;
	}
    
	ctxt . Throw();
}

void OXTInterfaceStackFileVersionFree(OXTExecContext& ctxt, OXTInterfaceStackFileVersion& p_version)
{

}

static OXTExecCustomTypeInfo _kOXTInterfaceStackFileVersionTypeInfo =
{
	"Interface.StackFileVersion",
	sizeof(OXTInterfaceStackFileVersion),
	(void *)OXTInterfaceStackFileVersionParse,
	(void *)OXTInterfaceStackFileVersionFormat,
	(void *)OXTInterfaceStackFileVersionFree,
};

//////////

//////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceLookAndFeelElementInfo[] =
{	
	{ "Appearance Manager", LF_AM, false },
	{ "Motif", LF_MOTIF, false },
	{ "Macintosh", LF_MAC, false },
	{ "Windows 95", LF_WIN95, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceLookAndFeelTypeInfo =
{
	"Interface.LookAndFeel",
	sizeof(_kOXTInterfaceLookAndFeelElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceLookAndFeelElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTInterfacePaintCompressionElementInfo[] =
{
	{ "png", EX_PNG, false },
	{ "jpeg", EX_JPEG, false },
	{ "gif", EX_GIF, false },
	{ "rle", EX_PBM, false },
	// OXT-Beyond: changed images hold their pixels uncompressed until their
	//   data is needed (OXTImage::setbitmap). EX_RAW, the export format of
	//   plain pixels, is what nothing else sets this property to.
	{ "none", EX_RAW, false },
};

static OXTExecEnumTypeInfo _kOXTInterfacePaintCompressionTypeInfo =
{
	"Interface.PaintCompression",
	sizeof(_kOXTInterfacePaintCompressionElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfacePaintCompressionElementInfo,
};

//////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceProcessTypeElementInfo[] =
{
	{ "background", 0, false },
	{ "foreground", 1, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceProcessTypeTypeInfo =
{
	"Interface.ProcessType",
	sizeof(_kOXTInterfaceProcessTypeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceProcessTypeElementInfo,
};

//////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceSelectionModeElementInfo[] =
{
	{ "surround", 0, false },
	{ "intersect", 1, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceSelectionModeTypeInfo =
{
	"Interface.ProcessType",
	sizeof(_kOXTInterfaceSelectionModeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceSelectionModeElementInfo,
};

//////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceSystemAppearanceElementInfo[] =
{
	{ "light", 0, false },
	{ "dark", 1, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceSystemAppearanceTypeInfo =
{
	"Interface.ProcessType",
	sizeof(_kOXTInterfaceSystemAppearanceElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceSystemAppearanceElementInfo,
};

////////////////////////////////////////////////////////////////////////////////

OXTExecEnumTypeInfo *kOXTInterfaceLookAndFeelTypeInfo = &_kOXTInterfaceLookAndFeelTypeInfo;
OXTExecCustomTypeInfo *kOXTInterfaceBackdropTypeInfo = &_kOXTInterfaceBackdropTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfacePaintCompressionTypeInfo = &_kOXTInterfacePaintCompressionTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceProcessTypeTypeInfo = &_kOXTInterfaceProcessTypeTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceSelectionModeTypeInfo = &_kOXTInterfaceSelectionModeTypeInfo;
OXTExecCustomTypeInfo *kOXTInterfaceStackFileVersionTypeInfo = &_kOXTInterfaceStackFileVersionTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceSystemAppearanceTypeInfo = &_kOXTInterfaceSystemAppearanceTypeInfo;

////////////////////////////////////////////////////////////////////////////////

static OXTInterfaceBackdrop OXTbackdrop;
static OXTPatternRef OXTbackdroppattern;
static uint4 OXTiconid;
static OXTStringRef OXTiconmenu;
static uint4 OXTstatusiconid;
static OXTStringRef OXTstatusiconmenu;
static OXTStringRef OXTstatusicontooltip;

// OXT-Beyond: what the properties below keep, and nothing outside this file
// reads. As with the variables above, OXTInterfaceInitialize makes them as the
// engine starts, OXTInterfaceFinalize frees them as it ends, and the thread
// that runs scripts is the only one that uses them.
struct OXTInterfaceSettings
{
	// The names that scripts gave the colors
	OXTStringRef pen_color_name = nil;
	OXTStringRef brush_color_name = nil;
	OXTStringRef accent_color_name = nil;
	OXTStringRef hilite_color_name = nil;
	OXTStringRef selection_handle_color_name = nil;

	// The ids of the pictures that the paint tools use
	uint4 pen_pattern = PI_PATTERNS;
	uint4 brush_pattern = PI_PATTERNS;
	uint4 brush = 108;
	uint4 spray = 134;
	uint4 eraser = 102;

	// The dialogData, any value. The answer and ask commands pass it to their
	// dialogs, and take the answer from it (exec-dialog.cpp). It is nil, which
	// is nothing to a script, until there is one
	OXTValueRef dialog_data = nil;

	// Which of its eight pictures the busy cursor shows next
	uint2 next_busy_cursor = 0;

	// These are only kept: they change nothing that the engine does
	bool pointer_focus = true;
	bool dont_use_navigation_services = false;
	bool shared_memory = false;
	uint2 extend_key = 5;
};

static OXTInterfaceSettings s_settings;

void OXTInterfaceResetPaintToolSettings(void)
{
	OXTPaintToolSettings& t_tools = OXTInterfaceChangeSettings() . paint_tools;
	t_tools . centered = false;
	t_tools . filled = false;
	t_tools . grid = false;
	t_tools . grid_size = 8;
	t_tools . line_size = 1;
	t_tools . poly_sides = 4;
	t_tools . round_ends = false;
	t_tools . slices = 16;
	OXTInterfacePickPenColor(OXTPaintToolSettings() . pen_color);
	OXTInterfacePickBrushColor(OXTPaintToolSettings() . brush_color);
}

static void set_dashes(const uint1 *p_dashes, uint2 p_count)
{
	OXTMemoryDeleteArray(const_cast<uint1 *>(OXTInterfacePaintToolSettings() . dashes));
	OXTInterfaceChangeSettings() . paint_tools . dashes = p_dashes;
	OXTInterfaceChangeSettings() . paint_tools . dash_count = p_count;
}

// The stackFileType that an engine begins with: one whose own file has a name that
// begins with "rev" makes MetaCard's
static OXTStringRef default_stack_file_type(void)
{
	uindex_t t_name;
	if (!OXTStringLastIndexOfChar(OXTStartupGetEnginePath(), PATH_SEPARATOR, OXTStringGetLength(OXTStartupGetEnginePath()), kOXTStringOptionCompareExact, t_name))
		t_name = 0;
	else
		t_name++;
	
	if (OXTStringFind(OXTStartupGetEnginePath(), OXTRangeMake(t_name, 3), OXTSTR("rev"), kOXTStringOptionCompareExact, nil))
		return OXTSTR("MCRDMSTK");
	return OXTSTR("RevoRSTK");
}

void OXTInterfaceInitialize(OXTExecContext& ctxt)
{
	s_settings = OXTInterfaceSettings();
	OXTInterfaceChangeSettings() . formats . stack_file_type = OXTValueRetain(default_stack_file_type());
	OXTInterfaceChangeSettings() . windows . system_file_selector = OXTscreen -> hasfeature(PLATFORM_FEATURE_OS_FILE_DIALOGS);
	OXTInterfaceChangeSettings() . windows . system_color_selector = OXTscreen -> hasfeature(PLATFORM_FEATURE_OS_COLOR_DIALOGS);
	OXTInterfaceChangeSettings() . windows . system_print_selector = OXTscreen -> hasfeature(PLATFORM_FEATURE_OS_PRINT_DIALOGS);
	OXTInterfaceBackdropInit(ctxt, OXTbackdrop);
	OXTbackdroppattern = nil;
	OXTiconid = 0;
	OXTiconmenu = (OXTStringRef)OXTValueRetain(kOXTEmptyString);
	OXTstatusiconid = 0;
	OXTstatusiconmenu = (OXTStringRef)OXTValueRetain(kOXTEmptyString);
	OXTstatusicontooltip = (OXTStringRef)OXTValueRetain(kOXTEmptyString);
}

void OXTInterfaceFinalize(OXTExecContext& ctxt)
{
	OXTValueRelease(s_settings . pen_color_name);
	OXTValueRelease(s_settings . brush_color_name);
	OXTValueRelease(s_settings . accent_color_name);
	OXTValueRelease(s_settings . hilite_color_name);
	OXTValueRelease(s_settings . selection_handle_color_name);
	OXTValueRelease(s_settings . dialog_data);
	s_settings = OXTInterfaceSettings();
	OXTInterfaceFinalizeSettings();
	set_dashes(nil, 0);
	OXTInterfaceBackdropFree(ctxt, OXTbackdrop);
	OXTValueRelease(OXTiconmenu);
	OXTValueRelease(OXTstatusiconmenu);
	OXTValueRelease(OXTstatusicontooltip);
}

////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceGetDialogData(OXTExecContext& ctxt, OXTValueRef& r_value)
{
	r_value = OXTValueRetain(s_settings . dialog_data != nil ? s_settings . dialog_data : kOXTNull);
}

void OXTInterfaceSetDialogData(OXTExecContext& ctxt, OXTValueRef p_value)
{
	OXTValueRef t_value;
	if (!OXTValueCopy(p_value, t_value))
	{
		ctxt . Throw();
		return;
	}
	OXTValueRelease(s_settings . dialog_data);
	s_settings . dialog_data = t_value;
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceGetLookAndFeel(OXTExecContext& ctxt, intenum_t& r_value)
{
	if (OXTThemeGetCurrent() != nil)
		r_value = LF_AM;
	else
		r_value = OXTThemeGetLook();
}

void OXTInterfaceSetLookAndFeel(OXTExecContext& ctxt, intenum_t p_value)
{
	// (A handler of the messages about the focus may delete the field)
	OXTFieldHandle oldactive(OXTField::getactive());
	if (oldactive)
		oldactive->kunfocus();
	if (OXTThemeSetLook(p_value))
	{
		if (IsMacEmulatedLF())
		{
			OXTTemplatesGetScrollbar()->alloccolors();
			OXTTemplatesGetButton()->allocicons();
		}

		// MW-2011-08-17: [[ Redraw ]] Changing theme means we must dirty
		//   everything.
		OXTRedrawDirtyScreen();
	}
	if (oldactive)
		oldactive->kfocus();
}

void OXTInterfaceGetScreenMouseLoc(OXTExecContext& ctxt, OXTPoint& r_value)
{
	int2 mx, my;
	OXTscreen->querymouse(mx, my);
	r_value . x = mx;
	r_value . y = my;
}

void OXTInterfaceSetScreenMouseLoc(OXTExecContext& ctxt, OXTPoint p_value)
{
	OXTscreen->setmouse(p_value . x, p_value . y);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceGetBackdrop(OXTExecContext& ctxt, OXTInterfaceBackdrop& r_backdrop)
{
	OXTInterfaceBackdropCopy(ctxt, OXTbackdrop, r_backdrop);
}

void OXTInterfaceSetBackdrop(OXTExecContext& ctxt, const OXTInterfaceBackdrop& p_backdrop)
{
	if (OXTInterfaceBackdropIsEqualTo(p_backdrop, OXTbackdrop))
		return;
	
	OXTInterfaceBackdropFree(ctxt, OXTbackdrop);
	OXTInterfaceBackdropCopy(ctxt, p_backdrop, OXTbackdrop);
	if (ctxt . HasError())
		return;

	if (OXTbackdroppattern != nil)
	{
		OXTPatternFree(OXTbackdroppattern);
		OXTbackdroppattern = nil;
	}

	switch (p_backdrop . type)
	{
	case kOXTInterfaceBackdropTypeNone:
		OXTscreen -> disablebackdrop();
		OXTscreen -> configurebackdrop(OXTscreen -> getwhite(), nil);
		return;
	case kOXTInterfaceBackdropTypeColor:
		OXTscreen -> configurebackdrop(OXTbackdrop . named_color . color, nil);
		OXTscreen -> enablebackdrop();
		break;
	case kOXTInterfaceBackdropTypePattern:
		OXTbackdroppattern = OXTPatternAllocate(p_backdrop . pattern, ctxt . GetObject());
		OXTscreen -> configurebackdrop(OXTbackdrop . named_color . color, OXTbackdroppattern);
		OXTscreen -> enablebackdrop();
		break;
	}
}

void OXTInterfaceGetBufferImages(OXTExecContext& ctxt, bool &r_value)
{
	r_value = OXTInterfaceControlSettings() . buffer_hidden_images;
}

void OXTInterfaceSetBufferImages(OXTExecContext& ctxt, bool p_value)
{
	OXTInterfaceChangeSettings() . controls . buffer_hidden_images = p_value;
}

void OXTInterfaceGetSystemFileSelector(OXTExecContext& ctxt, bool &r_value)
{
	r_value = OXTInterfaceWindowSettings() . system_file_selector;
}

void OXTInterfaceSetSystemFileSelector(OXTExecContext& ctxt, bool p_value)
{
	OXTInterfaceChangeSettings() . windows . system_file_selector = p_value;
}

void OXTInterfaceGetSystemColorSelector(OXTExecContext& ctxt, bool &r_value)
{
	r_value = OXTInterfaceWindowSettings() . system_color_selector;
}

void OXTInterfaceSetSystemColorSelector(OXTExecContext& ctxt, bool p_value)
{
	OXTInterfaceChangeSettings() . windows . system_color_selector = p_value;
}

void OXTInterfaceGetSystemPrintSelector(OXTExecContext& ctxt, bool &r_value)
{
	r_value = OXTInterfaceWindowSettings() . system_print_selector;
}

void OXTInterfaceSetSystemPrintSelector(OXTExecContext& ctxt, bool p_value)
{
	OXTInterfaceChangeSettings() . windows . system_print_selector = p_value;
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceGetPaintCompression(OXTExecContext& ctxt, intenum_t& r_value)
{
	r_value = OXTInterfaceFormatSettings() . paint_compression;
}

void OXTInterfaceSetPaintCompression(OXTExecContext& ctxt, intenum_t p_value)
{
	OXTInterfaceChangeSettings() . formats . paint_compression = (Export_format)p_value;
}

//////////

void OXTInterfaceGetBrushBackColor(OXTExecContext& ctxt, OXTValueRef& r_color)
{
	r_color = OXTValueRetain(kOXTEmptyString);
}

void OXTInterfaceSetBrushBackColor(OXTExecContext& ctxt, OXTValueRef color)
{
	// NO-OP
}

void OXTInterfaceGetPenBackColor(OXTExecContext& ctxt, OXTValueRef& r_color)
{
	r_color = OXTValueRetain(kOXTEmptyString);
}

void OXTInterfaceSetPenBackColor(OXTExecContext& ctxt, OXTValueRef color)
{
	// NO-OP
}

//////////

void OXTInterfaceGetBrushColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	get_interface_color(OXTInterfacePaintToolSettings() . brush_color, s_settings . brush_color_name, r_color);
}

void OXTInterfaceSetBrushColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& p_color)
{
	OXTImage::forgetedited();
	OXTPatternFree(OXTInterfaceChangeSettings() . paint_tools . brush_pattern);
	set_interface_color(OXTInterfaceChangeSettings() . paint_tools . brush_color, s_settings . brush_color_name, p_color);
}

void OXTInterfaceGetPenColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	get_interface_color(OXTInterfacePaintToolSettings() . pen_color, s_settings . pen_color_name, r_color);
}

void OXTInterfaceSetPenColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& p_color)
{
	OXTImage::forgetedited();
	OXTPatternFree(OXTInterfaceChangeSettings() . paint_tools . pen_pattern);
	set_interface_color(OXTInterfaceChangeSettings() . paint_tools . pen_color, s_settings . pen_color_name, p_color);
}

void OXTInterfaceGetBrushPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern)
{
    // PI_PATTERNS should return empty
    if (s_settings . brush_pattern == PI_PATTERNS)
        r_pattern = nil;
    else if (s_settings . brush_pattern <= PI_END && s_settings . brush_pattern > PI_PATTERNS)
        *r_pattern = s_settings . brush_pattern - PI_PATTERNS;
    else
        *r_pattern = s_settings . brush_pattern;
}

void OXTInterfaceSetBrushPattern(OXTExecContext& ctxt, uinteger_t* pattern)
{
    OXTPatternRef newpm;
    newpm = nil;
    
    // Setting to 0 should clear
    if (pattern != nil && *pattern != 0)
    {
        if (*pattern <= PI_END - PI_PATTERNS)
            *pattern += PI_PATTERNS;
        
        newpm = OXTPatternAllocate(*pattern, ctxt . GetObject());
        if (newpm == None)
        {
            ctxt . LegacyThrow(EE_PROPERTY_BRUSHPATNOIMAGE);
            return;
        }
        s_settings . brush_pattern = *pattern;
    }
    else
        s_settings . brush_pattern = PI_PATTERNS;
    
	OXTImage::forgetedited();
	OXTPatternFree(OXTInterfaceChangeSettings() . paint_tools . brush_pattern);
	OXTInterfaceChangeSettings() . paint_tools . brush_pattern = newpm;
}

void OXTInterfaceGetPenPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern)
{
    // PI_PATTERNS should return empty
    if (s_settings . pen_pattern == PI_PATTERNS)
        r_pattern = nil;
    else if (s_settings . pen_pattern <= PI_END && s_settings . pen_pattern > PI_PATTERNS)
        *r_pattern = s_settings . pen_pattern - PI_PATTERNS;
    else
        *r_pattern = s_settings . pen_pattern;
}

void OXTInterfaceSetPenPattern(OXTExecContext& ctxt, uinteger_t* pattern)
{
    OXTPatternRef newpm;
    newpm = nil;
    
    // Setting to 0 should clear
    if (pattern != nil && *pattern != 0)
    {
        if (*pattern <= PI_END - PI_PATTERNS)
            *pattern += PI_PATTERNS;
        
        newpm = OXTPatternAllocate(*pattern, ctxt . GetObject());
        if (newpm == nil)
        {
            ctxt . LegacyThrow(EE_PROPERTY_PENPATNOIMAGE);
            return;
        }
        s_settings . pen_pattern = *pattern;
    }
    else
        s_settings . pen_pattern = PI_PATTERNS;
    
	OXTImage::forgetedited();
	OXTPatternFree(OXTInterfaceChangeSettings() . paint_tools . pen_pattern);
	OXTInterfaceChangeSettings() . paint_tools . pen_pattern = newpm;
}

void OXTInterfaceGetFilled(OXTExecContext& ctxt, bool& r_filled)
{
	r_filled = OXTInterfacePaintToolSettings() . filled;
}

void OXTInterfaceSetFilled(OXTExecContext& ctxt, bool p_filled)
{
	OXTInterfaceChangeSettings() . paint_tools . filled = p_filled;
}

void OXTInterfaceGetPolySides(OXTExecContext& ctxt, uinteger_t& r_sides)
{
	r_sides = OXTInterfacePaintToolSettings() . poly_sides;
}

void OXTInterfaceSetPolySides(OXTExecContext& ctxt, uinteger_t p_sides)
{
	OXTInterfaceChangeSettings() . paint_tools . poly_sides = OXTU_max(3U, OXTU_min(p_sides, (uinteger_t)OXTscreen->getmaxpoints()));
}

void OXTInterfaceGetLineSize(OXTExecContext& ctxt, uinteger_t& r_size)
{
	r_size = OXTInterfacePaintToolSettings() . line_size;
}

void OXTInterfaceSetLineSize(OXTExecContext& ctxt, uinteger_t p_size)
{
	OXTInterfaceChangeSettings() . paint_tools . line_size = p_size;
}

void OXTInterfaceGetRoundRadius(OXTExecContext& ctxt, uinteger_t& r_radius)
{
	r_radius = OXTInterfacePaintToolSettings() . round_radius;
}

void OXTInterfaceSetRoundRadius(OXTExecContext& ctxt, uinteger_t p_radius)
{
	OXTInterfaceChangeSettings() . paint_tools . round_radius = p_radius;
}

void OXTInterfaceGetStartAngle(OXTExecContext& ctxt, uinteger_t& r_angle)
{
	r_angle = OXTInterfacePaintToolSettings() . start_angle;
}

void OXTInterfaceSetStartAngle(OXTExecContext& ctxt, uinteger_t p_angle)
{
	OXTInterfaceChangeSettings() . paint_tools . start_angle = p_angle % 360;
}

void OXTInterfaceGetArcAngle(OXTExecContext& ctxt, uinteger_t& r_angle)
{
	r_angle = OXTInterfacePaintToolSettings() . arc_angle;
}

void OXTInterfaceSetArcAngle(OXTExecContext& ctxt, uinteger_t p_angle)
{
	OXTInterfaceChangeSettings() . paint_tools . arc_angle = p_angle % 361;
}

void OXTInterfaceGetRoundEnds(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTInterfacePaintToolSettings() . round_ends;
}

void OXTInterfaceSetRoundEnds(OXTExecContext& ctxt, bool p_value)
{
	OXTInterfaceChangeSettings() . paint_tools . round_ends = p_value;
}

void OXTInterfaceGetDashes(OXTExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_dashes)
{
    OXTAutoArray<uinteger_t> t_dashes;
    
    for (uindex_t i = 0; i < OXTInterfacePaintToolSettings() . dash_count; i++)
        OXTOrTellScript(t_dashes . Push(OXTInterfacePaintToolSettings() . dashes[i]));
    
    t_dashes . Take(r_dashes, r_count);
}

void OXTInterfaceSetDashes(OXTExecContext& ctxt, uindex_t p_count, uinteger_t* p_dashes)
{
    OXTAutoArray<uint1> t_dashes;
    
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
        if (!t_dashes . Push((uint1)p_dashes[i]))
        {
            ctxt . Throw();
            return;
        }
        t_dash_length += p_dashes[i];
    }
    
    t_dashes . Take(newdashes, t_new_count);
    newndashes = t_new_count;
    
    // OXT-Beyond: the dashes are C heap memory (OXTAutoArray made them), so
    //   they are freed with OXTMemoryDeleteArray, not delete.
    if (newndashes > 0 && t_dash_length == 0)
    {
        OXTMemoryDeleteArray(newdashes);
        newdashes = nil;
        newndashes = 0;
    }
    
	set_dashes(newdashes, newndashes);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceGetRecentCards(OXTExecContext& ctxt, OXTStringRef& r_cards)
{
	if (OXTRecentCardsCopyList(ctxt, nil, P_LONG_ID, r_cards))
		return;

	ctxt . Throw();
}

void OXTInterfaceGetRecentNames(OXTExecContext& ctxt, OXTStringRef& r_names)
{
	if (OXTRecentCardsCopyList(ctxt, nil, P_SHORT_NAME, r_names))
		return;

	ctxt . Throw();
}

void OXTInterfaceGetEditBackground(OXTExecContext& ctxt, bool& r_value)
{
	OXTDefaultStackGet() -> getboolprop(ctxt, 0, P_EDIT_BACKGROUND, False, r_value);
}

void OXTInterfaceSetEditBackground(OXTExecContext& ctxt, bool p_new_value)
{
	OXTDefaultStackGet() -> setboolprop(ctxt, 0, P_EDIT_BACKGROUND, False, p_new_value);
}

void OXTInterfaceGetLockScreen(OXTExecContext& ctxt, bool& r_value)
{
	// MW-2011-08-18: [[ Redraw ]] Update to use redraw.
	r_value = OXTRedrawIsScreenLocked();
}

void OXTInterfaceSetLockScreen(OXTExecContext& ctxt, bool p_new_lock)
{
	// MW-2011-08-18: [[ Redraw ]] Update to use redraw methods.
	if (p_new_lock)
		OXTRedrawLockScreen();
	else
		OXTRedrawUnlockScreenWithEffects();
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceGetAccentColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	get_interface_color(OXTInterfaceSystemColorSettings() . accent_color, s_settings . accent_color_name, r_color);
}

void OXTInterfaceSetAccentColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& p_color)
{
	set_interface_color(OXTInterfaceChangeSettings() . system_colors . accent_color, s_settings . accent_color_name, p_color);
}

void OXTInterfaceGetHiliteColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	get_interface_color(OXTInterfaceSystemColorSettings() . hilite_color, s_settings . hilite_color_name, r_color);
}

void OXTInterfaceSetHiliteColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& p_color)
{
	set_interface_color(OXTInterfaceChangeSettings() . system_colors . hilite_color, s_settings . hilite_color_name, p_color);
}

void OXTInterfaceGetLinkColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	get_interface_color(OXTInterfaceLinkSettings() . color, OXTInterfaceLinkSettings() . colorname, r_color);
}

void OXTInterfaceSetLinkColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& p_color)
{
	set_interface_color(OXTInterfaceChangeSettings() . links . color, OXTInterfaceChangeSettings() . links . colorname, p_color);
	
	// MW-2011-08-17: [[ Redraw ]] Global property could affect anything so dirty screen.
	OXTRedrawDirtyScreen();
}

void OXTInterfaceGetLinkHiliteColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	// PM-2015-10-26: [[ Bug 16280 ]] Make sure the correct color is returned
	get_interface_color(OXTInterfaceLinkSettings() . hilitecolor, OXTInterfaceLinkSettings() . hilitecolorname, r_color);
}

void OXTInterfaceSetLinkHiliteColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& p_color)
{
	set_interface_color(OXTInterfaceChangeSettings() . links . hilitecolor, OXTInterfaceChangeSettings() . links . hilitecolorname, p_color);
	
	// MW-2011-08-17: [[ Redraw ]] Global property could affect anything so dirty screen.
	OXTRedrawDirtyScreen();
}

void OXTInterfaceGetLinkVisitedColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	get_interface_color(OXTInterfaceLinkSettings() . visitedcolor, OXTInterfaceLinkSettings() . visitedcolorname, r_color);
}

void OXTInterfaceSetLinkVisitedColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& p_color)
{
	set_interface_color(OXTInterfaceChangeSettings() . links . visitedcolor, OXTInterfaceChangeSettings() . links . visitedcolorname, p_color);
	
	// MW-2011-08-17: [[ Redraw ]] Global property could affect anything so dirty screen.
	OXTRedrawDirtyScreen();
}

void OXTInterfaceGetUnderlineLinks(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTInterfaceLinkSettings() . underline == True;
}

void OXTInterfaceSetUnderlineLinks(OXTExecContext& ctxt, bool p_value)
{
	OXTInterfaceChangeUnderlineLinks(p_value);
	
	// MW-2011-08-17: [[ Redraw ]] Global property could affect anything so dirty screen.
	OXTRedrawDirtyScreen();
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceGetSelectGroupedControls(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTInterfaceControlSettings() . select_grouped_controls;
}

void OXTInterfaceSetSelectGroupedControls(OXTExecContext& ctxt, bool p_value)
{
	OXTInterfaceChangeSettings() . controls . select_grouped_controls = p_value;
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceGetIcon(OXTExecContext& ctxt, uinteger_t& r_icon)
{
	r_icon = OXTiconid;
}

void OXTInterfaceSetIcon(OXTExecContext& ctxt, uinteger_t p_icon)
{
	OXTiconid = p_icon;
	OXTscreen -> seticon(OXTiconid);
}

void OXTInterfaceGetIconMenu(OXTExecContext& ctxt, OXTStringRef& r_menu)
{
	r_menu = (OXTStringRef)OXTValueRetain(OXTiconmenu);
}

void OXTInterfaceSetIconMenu(OXTExecContext& ctxt, OXTStringRef p_menu)
{
	OXTValueAssign(OXTiconmenu, p_menu);
	OXTscreen -> seticonmenu(OXTiconmenu);
}

void OXTInterfaceGetStatusIcon(OXTExecContext& ctxt, uinteger_t& r_icon)
{
	r_icon = OXTstatusiconid;
}

void OXTInterfaceSetStatusIcon(OXTExecContext& ctxt, uinteger_t p_icon)
{
	if (OXTstatusiconid == p_icon)
		return;
		
	OXTstatusiconid = p_icon;
	OXTscreen -> configurestatusicon(OXTstatusiconid, OXTstatusiconmenu, OXTstatusicontooltip);
}

void OXTInterfaceGetStatusIconToolTip(OXTExecContext& ctxt, OXTStringRef& r_tooltip)
{
	r_tooltip = (OXTStringRef)OXTValueRetain(OXTstatusicontooltip);
}

void OXTInterfaceSetStatusIconToolTip(OXTExecContext& ctxt, OXTStringRef p_tooltip)
{
	OXTValueAssign(OXTstatusicontooltip, p_tooltip);
	OXTscreen -> configurestatusicon(OXTstatusiconid, OXTstatusiconmenu, OXTstatusicontooltip);
}

void OXTInterfaceGetStatusIconMenu(OXTExecContext& ctxt, OXTStringRef& r_icon_menu)
{
	r_icon_menu = (OXTStringRef)OXTValueRetain(OXTstatusiconmenu);
}

void OXTInterfaceSetStatusIconMenu(OXTExecContext& ctxt, OXTStringRef p_icon_menu)
{
	OXTValueAssign(OXTstatusiconmenu, p_icon_menu);
	OXTscreen -> configurestatusicon(OXTstatusiconid, OXTstatusiconmenu, OXTstatusicontooltip);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceGetAllowInlineInput(OXTExecContext& ctxt, bool &r_value)
{
	r_value = OXTInterfaceControlSettings() . allow_inline_input;
}

void OXTInterfaceSetAllowInlineInput(OXTExecContext& ctxt, bool p_value)
{
	OXTInterfaceChangeSettings() . controls . allow_inline_input = p_value;
}

void OXTInterfaceGetDragDelta(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTInterfacePointerSettings() . drag_delta;
}

void OXTInterfaceSetDragDelta(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTInterfaceChangeSettings() . pointer . drag_delta = p_value;
}

void OXTInterfaceGetStackFileType(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	r_value = OXTValueRetain(OXTInterfaceFormatSettings() . stack_file_type);
}

void OXTInterfaceSetStackFileType(OXTExecContext& ctxt, OXTStringRef p_value)
{
	OXTValueAssign(OXTInterfaceChangeSettings() . formats . stack_file_type, p_value);
}

void OXTInterfaceGetStackFileVersion(OXTExecContext& ctxt, OXTInterfaceStackFileVersion& r_value)
{
    r_value . version = OXTInterfaceFormatSettings() . stack_file_version;
}

void OXTInterfaceSetStackFileVersion(OXTExecContext& ctxt, const OXTInterfaceStackFileVersion& p_version)
{
	OXTInterfaceChangeSettings() . formats . stack_file_version = p_version . version;
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceGetProcessType(OXTExecContext& ctxt, intenum_t& r_value)
{
	r_value = OXTS_processtypeisforeground() ? 1 : 0;
}

void OXTInterfaceSetProcessType(OXTExecContext& ctxt, intenum_t p_value)
{
	bool t_wants_foreground;
	if (p_value == 0)
		t_wants_foreground = false;
	else
		t_wants_foreground = true;
		
	if (OXTS_changeprocesstype(t_wants_foreground))
		return;
		
	ctxt . LegacyThrow(EE_PROCESSTYPE_NOTPOSSIBLE);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceGetShowInvisibles(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTInterfaceControlSettings() . show_invisibles;
}

void OXTInterfaceSetShowInvisibles(OXTExecContext& ctxt, bool p_value)
{
	OXTInterfaceChangeSettings() . controls . show_invisibles = p_value;
	
	// MW-2011-08-17: [[ Redraw ]] Things are now visible that weren't before so dirty the screen.
	OXTRedrawDirtyScreen();
}

void OXTInterfaceSetCursor(OXTExecContext& ctxt, uinteger_t& r_id, bool p_is_default, OXTCursorRef& r_cursor)
{
	if (r_id < PI_NCURSORS)
	{
		if (!p_is_default && r_id == PI_BUSY)
		{
			r_id = PI_BUSY1 + s_settings . next_busy_cursor;
			s_settings . next_busy_cursor = (s_settings . next_busy_cursor + 1) & 0x7;
		}
		r_cursor = OXTCursorsGetStandard(r_id);
	}
	else
	{
		// MW-2009-02-02: [[ Improved image search ]]
		// Search for the appropriate image object using the standard method - note
		// here we use the object attached to the execution context rather than the
		// 'parent' - this ensures that the search follows the use of behavior.
		OXTImage *newim;
		newim = ctxt . GetObject() -> resolveimageid(r_id);
		
		if (newim == nil)
		{
			if (r_id == 28)
				r_cursor = OXTCursorsGetStandard(PI_HAND);
			else if (r_id == 29)
				r_cursor = OXTCursorsGetStandard(PI_ARROW);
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
void OXTInterfaceGetCursor(OXTExecContext& ctxt, uinteger_t*& r_value)
{
    if (!OXTCursorsGetForScript(*r_value))
        r_value = NULL;
}

void OXTInterfaceSetCursor(OXTExecContext& ctxt, uinteger_t* p_value)
{
	OXTCursorRef t_cursor = nullptr;

    uinteger_t t_cursor_id;
    if (p_value == NULL)
        t_cursor_id = 0;
    else
        t_cursor_id = *p_value;

    OXTInterfaceSetCursor(ctxt, t_cursor_id, false, t_cursor);
    // PM-2015-03-17: [[ Bug 14965 ]] Error check to prevent a crash if cursor image not found
	if (t_cursor != nil && !ctxt.HasError())
	{
		OXTCursorsSetForScript(t_cursor, t_cursor_id);
		if (OXTInputGetMouseStack() != nil)
			OXTInputGetMouseStack()->resetcursor(True);
		else
			OXTDefaultStackGet()->resetcursor(True);
	}
}

void OXTInterfaceGetDefaultCursor(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTCursorsGetDefaultId();
}

void OXTInterfaceSetDefaultCursor(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTCursorRef t_cursor = nullptr;
	OXTInterfaceSetCursor(ctxt, p_value, true, t_cursor);
	
    // PM-2015-06-17: [[ Bug 15200 ]] Default cursor should reset when set to empty, thus t_cursor *can* be nil
    OXTCursorsSetDefault(t_cursor, p_value);
    if (OXTInputGetMouseStack() != nil)
        OXTInputGetMouseStack()->resetcursor(True);
    else
        OXTDefaultStackGet()->resetcursor(True);

}
void OXTInterfaceGetDefaultStack(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	OXTAutoValueRef t_value;
	if (OXTDefaultStackGet() -> names(P_NAME, &t_value))
		if (ctxt.ConvertToString(*t_value, r_value))
			return;
	
	ctxt.Throw();
}

void OXTInterfaceSetDefaultStack(OXTExecContext& ctxt, OXTStringRef p_value)
{
    OXTNewAutoNameRef t_name;
    if (!OXTNameCreate(p_value, &t_name))
    {
        ctxt . Throw();
        return;
    }
	OXTStack *sptr;
	sptr = OXTDefaultStackGet()->findstackname(*t_name);
	
	if (sptr == nil)
	{
		ctxt . LegacyThrow(EE_PROPERTY_NODEFAULTSTACK);
		return;
	}

	OXTDefaultStackSetForGood(sptr);
}

void OXTInterfaceGetDefaultMenubar(OXTExecContext& ctxt, OXTNameRef& r_value)
{	
	OXTGroup *t_menubar;
	t_menubar = OXTMenusGetDefaultMenubar();
	if (t_menubar == nil)
	{
		r_value = OXTValueRetain(kOXTEmptyName);
		return;
	}
	else
	{
		OXTAutoValueRef t_value;
		OXTAutoStringRef t_string;
		if (t_menubar->names(P_LONG_NAME, &t_value))
			if (ctxt.ConvertToString(*t_value, &t_string))
				if (OXTNameCreate(*t_string, r_value))
					return;
	}

	ctxt . Throw();
}

void OXTInterfaceSetDefaultMenubar(OXTExecContext& ctxt, OXTNameRef p_value)
{
	OXTGroup *gptr = (OXTGroup *)OXTDefaultStackGet()->getobjname(CT_GROUP, p_value);
																	 
	if (gptr == NULL)
	{
        // AL-2014-10-31: [[ Bug 13884 ]] Resolve chunk properly if the name is not found
        //  so that setting the defaultMenubar by the long id of a group works.
        OXTObjectPtr t_object;
        if (!OXTInterfaceTryToResolveObject(ctxt, OXTNameGetString(p_value), t_object) ||
            t_object . object -> gettype() != CT_GROUP)
        {
            ctxt . LegacyThrow(EE_PROPERTY_NODEFAULTMENUBAR);
            return;
        }
        gptr = (OXTGroup *)t_object . object;
	}
	
	OXTMenusSetDefaultMenubar(gptr);
	OXTscreen->updatemenubar(False);
}
void OXTInterfaceGetDragSpeed(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTInterfaceRateSettings() . drag_speed;
}

void OXTInterfaceSetDragSpeed(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTInterfaceChangeDragSpeed(p_value);
}

void OXTInterfaceGetMoveSpeed(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTInterfaceRateSettings() . move_speed;
}

void OXTInterfaceSetMoveSpeed(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTInterfaceChangeSettings() . rates . move_speed = p_value;
}

void OXTInterfaceGetLockCursor(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTCursorsAreLocked();
}

void OXTInterfaceSetLockCursor(OXTExecContext& ctxt, bool p_value)
{
	OXTCursorsSetLocked(p_value);
	if (!p_value)
		ctxt . GetObject()->getstack()->resetcursor(True);
}

void OXTInterfaceGetLockErrors(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTErrorDialogsAreLocked();
}

void OXTInterfaceSetLockErrors(OXTExecContext& ctxt, bool p_value)
{			
	OXTErrorDialogsSetReceiver(OXTObjectHandle(ctxt . GetObject()));
	OXTErrorDialogsSetLocked(p_value);
}

void OXTInterfaceGetLockMenus(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTMenusAreLocked();
}

void OXTInterfaceSetLockMenus(OXTExecContext& ctxt, bool p_value)
{
	OXTMenusSetLocked(p_value);
	OXTscreen->updatemenubar(True);
}

void OXTInterfaceGetLockMessages(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTMessagesAreLocked();
}

void OXTInterfaceSetLockMessages(OXTExecContext& ctxt, bool p_value)
{
	OXTMessagesSetLocked(p_value);
}

void OXTInterfaceGetLockMoves(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTscreen->getlockmoves() == True;
}

void OXTInterfaceSetLockMoves(OXTExecContext& ctxt, bool p_value)
{
	OXTscreen -> setlockmoves(p_value ? True : False);
}

void OXTInterfaceGetLockRecent(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTRecentCardsIsLocked();
}

void OXTInterfaceSetLockRecent(OXTExecContext& ctxt, bool p_value)
{
	OXTRecentCardsSetLocked(p_value);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceGetIdleRate(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTInterfaceRateSettings() . idle_rate;
}

void OXTInterfaceSetIdleRate(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTInterfaceChangeIdleRate(OXTU_max(p_value, (uint4)1));
}

void OXTInterfaceGetIdleTicks(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTInterfaceRateSettings() . idle_rate * 60 / 1000;
}

void OXTInterfaceSetIdleTicks(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTInterfaceChangeIdleRate(OXTU_max(p_value * 1000 / 60, (uint4)1));
}

void OXTInterfaceGetBlinkRate(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTInterfaceRateSettings() . blink_rate;
}

void OXTInterfaceSetBlinkRate(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTInterfaceChangeSettings() . rates . blink_rate = OXTU_max(p_value, (uint4)1);
}

void OXTInterfaceGetRepeatRate(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTInterfaceRateSettings() . repeat_rate;
}

void OXTInterfaceSetRepeatRate(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTInterfaceChangeSettings() . rates . repeat_rate = OXTU_max(p_value, (uint4)1);
}

void OXTInterfaceGetRepeatDelay(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTInterfaceRateSettings() . repeat_delay;
}

void OXTInterfaceSetRepeatDelay(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTInterfaceChangeSettings() . rates . repeat_delay = p_value;
}

void OXTInterfaceGetTypeRate(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTInterfaceRateSettings() . typing_rate;
}

void OXTInterfaceSetTypeRate(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTInterfaceChangeSettings() . rates . typing_rate = p_value;
}

void OXTInterfaceGetSyncRate(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTInterfaceRateSettings() . sync_rate;
}

void OXTInterfaceSetSyncRate(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTInterfaceChangeSettings() . rates . sync_rate = OXTU_max(p_value, (uint4)1);
}

void OXTInterfaceGetEffectRate(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTInterfaceRateSettings() . effect_rate;
}

void OXTInterfaceSetEffectRate(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTInterfaceChangeSettings() . rates . effect_rate = p_value;
}

void OXTInterfaceGetDoubleDelta(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTInterfacePointerSettings() . double_delta;
}

void OXTInterfaceSetDoubleDelta(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTInterfaceChangeSettings() . pointer . double_delta = p_value;
}

void OXTInterfaceGetDoubleTime(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTInterfacePointerSettings() . double_time;
}

void OXTInterfaceSetDoubleTime(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTInterfaceChangeSettings() . pointer . double_time = p_value;
}

void OXTInterfaceGetTooltipDelay(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTInterfaceRateSettings() . tool_tip_delay;
}

void OXTInterfaceSetTooltipDelay(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTInterfaceChangeSettings() . rates . tool_tip_delay = p_value;
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceGetNavigationArrows(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTInterfaceControlSettings() . navigation_arrows;
}

void OXTInterfaceSetNavigationArrows(OXTExecContext& ctxt, bool p_value)
{
	OXTInterfaceChangeSettings() . controls . navigation_arrows = p_value;
}

void OXTInterfaceGetTextArrows(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTInterfaceControlSettings() . text_arrows;
}

void OXTInterfaceSetTextArrows(OXTExecContext& ctxt, bool p_value)
{
	OXTInterfaceChangeSettings() . controls . text_arrows = p_value;
}

void OXTInterfaceGetExtendKey(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_settings . extend_key;
}

void OXTInterfaceSetExtendKey(OXTExecContext& ctxt, uinteger_t p_value)
{
	s_settings . extend_key = p_value;
}

void OXTInterfaceGetPointerFocus(OXTExecContext& ctxt, bool& r_value)
{
	r_value = s_settings . pointer_focus;
}

void OXTInterfaceSetPointerFocus(OXTExecContext& ctxt, bool p_value)
{
	s_settings . pointer_focus = p_value;
}

void OXTInterfaceGetEmacsKeyBindings(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTInterfaceControlSettings() . emacs_key_bindings;
}

void OXTInterfaceSetEmacsKeyBindings(OXTExecContext& ctxt, bool p_value)
{
	OXTInterfaceChangeSettings() . controls . emacs_key_bindings = p_value;
}

void OXTInterfaceGetRaiseMenus(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTInterfaceWindowSettings() . raise_menus;
}

void OXTInterfaceSetRaiseMenus(OXTExecContext& ctxt, bool p_value)
{
	OXTInterfaceChangeSettings() . windows . raise_menus = p_value;
}

// OXT-Beyond: the modifierRawKeys, false by default. When it is true, on
// macOS a modifier key (Shift, Control, Option, Command, Caps Lock) pressed
// or let go of alone sends rawKeyDown and rawKeyUp with the key's code, as
// on Windows and Linux (mac-keyboard.mm, flagsChanged). macOS sends no key
// event for them, only a change of the modifiers, so stacks there have
// never had these messages, and may not expect them: opt-in. It changes
// nothing on other platforms, where they are always sent.
void OXTInterfaceGetModifierRawKeys(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTInterfaceControlSettings() . modifier_raw_keys;
}

void OXTInterfaceSetModifierRawKeys(OXTExecContext& ctxt, bool p_value)
{
	OXTInterfaceChangeSettings() . controls . modifier_raw_keys = p_value;
}

void OXTInterfaceGetActivatePalettes(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTInterfaceWindowSettings() . activate_palettes;
}

void OXTInterfaceSetActivatePalettes(OXTExecContext& ctxt, bool p_value)
{
	OXTInterfaceChangeSettings() . windows . activate_palettes = p_value;
}

void OXTInterfaceGetHidePalettes(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTInterfaceWindowSettings() . hide_palettes;
}

void OXTInterfaceSetHidePalettes(OXTExecContext& ctxt, bool p_value)
{
	OXTInterfaceChangeSettings() . windows . hide_palettes = p_value;
    // MW-2014-04-23: [[ Bug 12080 ]] Make sure we update the hidesOnSuspend of all palettes.
#ifdef _MAC_DESKTOP
    OXTOpenStacksHidePalettesChanged();
#endif
}


void OXTInterfaceGetRaisePalettes(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTInterfaceWindowSettings() . raise_palettes;
}

void OXTInterfaceSetRaisePalettes(OXTExecContext& ctxt, bool p_value)
{
	// MW-2004-11-17: On Linux, effect a restack if 'raisepalettes' is changed
	OXTInterfaceChangeSettings() . windows . raise_palettes = p_value;
#ifdef LINUX
	OXTOpenStacksRaisePalettes(nil);
#endif
}

void OXTInterfaceGetRaiseWindows(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTInterfaceWindowSettings() . raise_windows;
}

void OXTInterfaceSetRaiseWindows(OXTExecContext& ctxt, bool p_value)
{
	OXTInterfaceChangeSettings() . windows . raise_windows = p_value;
	OXTscreen -> enactraisewindows();
}

void OXTInterfaceGetHideBackdrop(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTInterfaceWindowSettings() . hide_backdrop;
}

void OXTInterfaceSetHideBackdrop(OXTExecContext& ctxt, bool p_value)
{
	OXTInterfaceChangeSettings() . windows . hide_backdrop = p_value;
}

void OXTInterfaceGetDontUseNavigationServices(OXTExecContext& ctxt, bool& r_value)
{
	r_value = s_settings . dont_use_navigation_services;
}

void OXTInterfaceSetDontUseNavigationServices(OXTExecContext& ctxt, bool p_value)
{
	s_settings . dont_use_navigation_services = p_value;
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceGetProportionalThumbs(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTInterfaceControlSettings() . proportional_thumbs;
}

void OXTInterfaceSetProportionalThumbs(OXTExecContext& ctxt, bool p_value)
{
	if (IsMacLFAM())
		return;

	OXTInterfaceChangeSettings() . controls . proportional_thumbs = p_value;
	
	// MW-2011-08-17: [[ Redraw ]] This affects the redraw of any scrollbar so dirty everything.
	OXTRedrawDirtyScreen();
}

void OXTInterfaceGetSharedMemory(OXTExecContext& ctxt, bool& r_value)
{
	r_value = s_settings . shared_memory;
}

void OXTInterfaceSetSharedMemory(OXTExecContext& ctxt, bool p_value)
{
	s_settings . shared_memory = p_value;
}

void OXTInterfaceGetScreenGamma(OXTExecContext& ctxt, double& r_value)
{
	r_value = OXTInterfaceFormatSettings() . screen_gamma;
}

void OXTInterfaceSetScreenGamma(OXTExecContext& ctxt, double p_value)
{
	OXTInterfaceChangeSettings() . formats . screen_gamma = p_value;
}

void OXTInterfaceGetSelectionMode(OXTExecContext& ctxt, intenum_t& r_value)
{
	r_value = OXTInterfaceControlSettings() . select_intersecting ? 1 : 0;
}

void OXTInterfaceSetSelectionMode(OXTExecContext& ctxt, intenum_t p_value)
{
	OXTInterfaceChangeSettings() . controls . select_intersecting = p_value != 0;
}

void OXTInterfaceGetSystemAppearance(OXTExecContext& ctxt, intenum_t& r_value)
{
	OXTSystemAppearance t_appearance;
	OXTscreen->getsystemappearance(t_appearance);
	r_value = (intenum_t)t_appearance;
}

// OXT-Beyond: the useSystemWindowColor. When true, a stack on macOS with no
// backgroundColor of its own is drawn in the system's window colour (light
// grey, or dark in dark mode) instead of the white LiveCode has always used
// there (mac-theme.mm). False by default, so that existing stacks look as
// they did; Windows and Linux use the system's window colour already, so it
// changes nothing there. Every open stack is redrawn when it changes.
void OXTInterfaceGetUseSystemWindowColor(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTInterfaceWindowSettings() . use_system_window_color;
}

void OXTInterfaceSetUseSystemWindowColor(OXTExecContext& ctxt, bool p_value)
{
	if (p_value == OXTInterfaceWindowSettings() . use_system_window_color)
		return;
	OXTInterfaceChangeSettings() . windows . use_system_window_color = p_value;
	
	OXTRedrawDirtyScreen();
}

// OXT-Beyond: the useDesktopAppearance (seth's decision, 2026-10-31). On
// Linux the systemAppearance has always been "light", whatever the desktop
// shows; while this is true it follows the desktop's light or dark setting
// (GNOME's color-scheme, else a GTK theme whose name says "dark": lnxdc.cpp),
// and systemAppearanceChanged is sent when that changes. False by default,
// so that existing stacks read what they always did. macOS and Windows
// follow their systems already, so it changes nothing there. When setting
// it changes the systemAppearance, scripts are told as for a switch.
void OXTInterfaceGetUseDesktopAppearance(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTInterfaceWindowSettings() . use_desktop_appearance;
}

void OXTInterfaceSetUseDesktopAppearance(OXTExecContext& ctxt, bool p_value)
{
	if (p_value == OXTInterfaceWindowSettings() . use_desktop_appearance)
		return;
	
	OXTSystemAppearance t_before, t_after;
	OXTscreen->getsystemappearance(t_before);
	OXTInterfaceChangeSettings() . windows . use_desktop_appearance = p_value;
	OXTscreen->getsystemappearance(t_after);
	
	if (t_before != t_after && OXTDefaultStackGet() != nil)
		OXTscreen -> delaymessage(OXTDefaultStackGet() -> getcurcard(), OXTM_system_appearance_changed);
}

void OXTInterfaceGetSelectionHandleColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	get_interface_color(OXTInterfaceSystemColorSettings() . selection_handle_color, s_settings . selection_handle_color_name, r_color);
}

void OXTInterfaceSetSelectionHandleColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& p_color)
{
	set_interface_color(OXTInterfaceChangeSettings() . system_colors . selection_handle_color, s_settings . selection_handle_color_name, p_color);

	// OXT-Beyond: (a graphic with an editMode has such handles without being selected)
	OXTRedrawDirtyScreen();
}

void OXTInterfaceGetWindowBoundingRect(OXTExecContext& ctxt, OXTRectangle& r_value)
{
	r_value = OXTInterfaceWindowSettings() . bounding_rect;
}

void OXTInterfaceSetWindowBoundingRect(OXTExecContext& ctxt, OXTRectangle p_value)
{
	OXTInterfaceChangeSettings() . windows . bounding_rect = p_value;
}

void OXTInterfaceGetJpegQuality(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTInterfaceFormatSettings() . jpeg_quality;
}

void OXTInterfaceSetJpegQuality(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTInterfaceChangeSettings() . formats . jpeg_quality = OXTU_min(p_value, (uint4)100);
}

void OXTInterfaceGetRelayerGroupedControls(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTInterfaceControlSettings() . relayer_grouped_controls;
}

void OXTInterfaceSetRelayerGroupedControls(OXTExecContext& ctxt, bool p_value)
{
	OXTInterfaceChangeRelayerGroupedControls(p_value);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceSetBrush(OXTExecContext& ctxt, Properties p_which, uinteger_t p_value)
{
	uint4 t_newbrush = p_value;
	if (t_newbrush <= (PI_PATTERNS-PI_BRUSHES))
		t_newbrush += PI_BRUSHES;

	// MW-2009-02-02: [[ Improved image search ]]
	// Search for the appropriate image object using the standard method - note
	// here we use the object attached to the execution context rather than the
	// 'parent' - this ensures that the search follows the use of behavior.
	OXTImage *newim;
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

void OXTInterfaceGetBrush(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_settings . brush > PI_BRUSHES && s_settings . brush <= PI_PATTERNS ? s_settings . brush - PI_BRUSHES : s_settings . brush;
}

void OXTInterfaceSetBrush(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTInterfaceSetBrush(ctxt, P_BRUSH, p_value);
}

void OXTInterfaceGetEraser(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_settings . eraser > PI_BRUSHES && s_settings . eraser <= PI_PATTERNS ? s_settings . eraser - PI_BRUSHES : s_settings . eraser;
}

void OXTInterfaceSetEraser(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTInterfaceSetBrush(ctxt, P_ERASER, p_value);
}

void OXTInterfaceGetSpray(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = s_settings . spray > PI_BRUSHES && s_settings . spray <= PI_PATTERNS ? s_settings . spray - PI_BRUSHES : s_settings . spray;
}

void OXTInterfaceSetSpray(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTInterfaceSetBrush(ctxt, P_SPRAY, p_value);
}

void OXTInterfaceGetCentered(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTInterfacePaintToolSettings() . centered;
}

void OXTInterfaceSetCentered(OXTExecContext& ctxt, bool p_value)
{
	OXTInterfaceChangeSettings() . paint_tools . centered = p_value;
}

void OXTInterfaceGetGrid(OXTExecContext& ctxt, bool& r_value)
{
	r_value = OXTInterfacePaintToolSettings() . grid;
}

void OXTInterfaceSetGrid(OXTExecContext& ctxt, bool p_value)
{
	OXTInterfaceChangeSettings() . paint_tools . grid = p_value;
}

void OXTInterfaceGetGridSize(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTInterfacePaintToolSettings() . grid_size;
}

void OXTInterfaceSetGridSize(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTInterfaceChangeSettings() . paint_tools . grid_size = OXTU_max(p_value, (uint4)1);
}

void OXTInterfaceGetSlices(OXTExecContext& ctxt, uinteger_t& r_value)
{
	r_value = OXTInterfacePaintToolSettings() . slices;
}

void OXTInterfaceSetSlices(OXTExecContext& ctxt, uinteger_t p_value)
{
	OXTInterfaceChangeSettings() . paint_tools . slices = p_value < 2 ? 2 : p_value;
}

void OXTInterfaceGetBeepLoudness(OXTExecContext& ctxt, integer_t& r_value)
{
	OXTscreen -> getbeep(P_BEEP_LOUDNESS, r_value);
}

void OXTInterfaceSetBeepLoudness(OXTExecContext& ctxt, integer_t p_value)
{
	OXTscreen -> setbeep(P_BEEP_LOUDNESS, p_value);
}

void OXTInterfaceGetBeepPitch(OXTExecContext& ctxt, integer_t& r_value)
{
	OXTscreen -> getbeep(P_BEEP_PITCH, r_value);
}

void OXTInterfaceSetBeepPitch(OXTExecContext& ctxt, integer_t p_value)
{
	OXTscreen -> setbeep(P_BEEP_PITCH, p_value);
}

void OXTInterfaceGetBeepDuration(OXTExecContext& ctxt, integer_t& r_value)
{
	OXTscreen -> getbeep(P_BEEP_DURATION, r_value);
}

void OXTInterfaceSetBeepDuration(OXTExecContext& ctxt, integer_t p_value)
{
	OXTscreen -> setbeep(P_BEEP_DURATION, p_value);
}

void OXTInterfaceGetBeepSound(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	if (!OXTscreen -> getbeepsound(r_value))
		r_value = OXTValueRetain(kOXTEmptyString);
}

void OXTInterfaceSetBeepSound(OXTExecContext& ctxt, OXTStringRef p_value)
{
	if (OXTscreen -> setbeepsound(p_value))
		return;

	ctxt . Throw();
}
void OXTInterfaceGetTool(OXTExecContext& ctxt, OXTStringRef& r_value)
{
	OXTMust(OXTStringFormat(r_value, "%s tool", OXTtoolnames[OXTToolsGetCurrent()]));
}

void OXTInterfaceSetTool(OXTExecContext& ctxt, OXTStringRef p_value)
{
	OXTToolsChoose(ctxt, p_value, T_UNDEFINED);
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceGetScreenRect(OXTExecContext& ctxt, bool p_working, bool p_effective, OXTRectangle& r_value)
{
	// (Without windows there is no screen, and it is 0,0,0,0)
	OXTDisplay t_display = OXTscreen -> getdisplays(p_effective) . get_main();
	r_value = p_working ? t_display . workarea : t_display . viewport;
}

void OXTInterfaceGetScreenRects(OXTExecContext& ctxt, bool p_working, bool p_effective, OXTStringRef& r_value)
{
	OXTAutoListRef t_list;
	bool t_success = true;

	t_success = OXTListCreateMutable('\n', &t_list);

	const OXTDisplayList& t_displays = OXTscreen->getdisplays(p_effective);

	for (uindex_t i = 0; t_success && i < t_displays . get_count(); i++)
	{
		OXTAutoStringRef t_string;
		OXTRectangle t_rect;

		t_rect = p_working ? t_displays[i].workarea : t_displays[i].viewport;
		t_success = OXTStringFormat(&t_string, "%d,%d,%d,%d", t_rect.x, t_rect.y,
			t_rect.x + t_rect.width, t_rect.y + t_rect.height) &&
			OXTListAppend(*t_list, *t_string);
	}

	if (t_success)
		t_success = OXTListCopyAsString(*t_list, r_value);

	if (t_success)
		return;

	ctxt.Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceEvalSelectedObjectAsObject(OXTExecContext& ctxt, OXTObjectPtr& r_object)
{
    OXTObject *t_object;
    t_object = OXTSelectedObjectsGetFirst();
    
    if (t_object != nil)
    {
        r_object . object = t_object;
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

void OXTInterfaceEvalTopStackAsObject(OXTExecContext& ctxt, OXTObjectPtr& r_object)
{
    if (OXTTopStackGet() != nil)
    {
        r_object . object = OXTTopStackGet();
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

void OXTInterfaceEvalClickStackAsObject(OXTExecContext& ctxt, OXTObjectPtr& r_object)
{
    if (OXTInputGetClickStack() != nil)
    {
        r_object . object = OXTInputGetClickStack();
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

void OXTInterfaceEvalMouseStackAsObject(OXTExecContext& ctxt, OXTObjectPtr& r_object)
{
    if (OXTInputGetMouseStack() != nil)
    {
        r_object . object = OXTInputGetMouseStack();
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

void OXTInterfaceEvalClickFieldAsObject(OXTExecContext& ctxt, OXTObjectPtr& r_object)
{
    if (OXTField *t_field = OXTField::getclicked())
    {
        r_object . object = t_field;
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

void OXTInterfaceEvalSelectedFieldAsObject(OXTExecContext& ctxt, OXTObjectPtr& r_object)
{
    if (OXTField *t_field = OXTField::getactive())
    {
        r_object . object = t_field;
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}
void OXTInterfaceEvalSelectedImageAsObject(OXTExecContext& ctxt, OXTObjectPtr& r_object)
{
    if (OXTImage *t_image = OXTImage::getactive())
    {
        r_object . object = t_image;
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}
void OXTInterfaceEvalFoundFieldAsObject(OXTExecContext& ctxt, OXTObjectPtr& r_object)
{
    if (OXTField *t_field = OXTField::getfound())
    {
        r_object . object = t_field;
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

void OXTInterfaceEvalMouseControlAsObject(OXTExecContext& ctxt, OXTObjectPtr& r_object)
{
    // OK-2009-01-19: Refactored to ensure behaviour is the same as the mouseControl.
    if (OXTInputGetMouseStack() != nil)
    {
        r_object . object = OXTInputGetMouseStack()->getcard()->getmousecontrol();
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

void OXTInterfaceEvalFocusedObjectAsObject(OXTExecContext& ctxt, OXTObjectPtr& r_object)
{
    OXTObject *t_object;
    t_object = OXTDefaultStackGet()->getcard()->getkfocused();
    
    if (t_object == nil)
        t_object = OXTDefaultStackGet()->getcard();
    
    if (t_object != nil)
    {
        r_object . object = t_object;
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOTARGET);
}

OXTStack *OXTInterfaceTryToEvalStackFromString(OXTStringRef p_data)
{
    OXTAutoStringRefAsNativeChars t_native_string;
    const char_t* t_string = nullptr;
    uindex_t t_length = 0;
    if (!t_native_string.Lock(p_data, t_string, t_length))
        return nullptr;
 
    OXTStack *t_stack = nullptr;
    IO_handle stream = OXTS_fakeopen(t_string, t_length);
    (void)OXTdispatcher->readfile(nullptr, nullptr, stream, t_stack);
    OXTS_close(stream);
    
    return t_stack;
}
                                           
void OXTInterfaceEvalBinaryStackAsObject(OXTExecContext& ctxt, OXTStringRef p_data, OXTObjectPtr& r_object)
{
    OXTStack *t_stack;
    t_stack = OXTInterfaceTryToEvalStackFromString(p_data);
    
    if (t_stack != nil)
    {
        r_object . object = t_stack;
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOSTACK);
}

void OXTInterfaceEvalDefaultStackAsObject(OXTExecContext& ctxt, OXTObjectPtr& r_object)
{
    if (OXTDefaultStackGet() != nil)
    {
        r_object . object = OXTDefaultStackGet();
        r_object . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOSTACK);
}

void OXTInterfaceEvalStackOfStackByName(OXTExecContext& ctxt, OXTObjectPtr p_parent, OXTNameRef p_name, OXTObjectPtr& r_stack)
{
    OXTStack *t_stack;
    t_stack = static_cast<OXTStack *>(p_parent . object) -> findstackname(p_name);
    if (t_stack != nil)
    {
        r_stack . object = t_stack;
        r_stack . part_id = p_parent . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOSTACK);
}

void OXTInterfaceEvalStackOfStackById(OXTExecContext& ctxt, OXTObjectPtr p_parent, uinteger_t p_id, OXTObjectPtr& r_stack)
{
    OXTStack *t_stack;
    t_stack = static_cast<OXTStack *>(p_parent . object) -> findstackid(p_id);
    
    if (t_stack != nil)
    {
        r_stack . object = t_stack;
        r_stack . part_id = p_parent . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOSTACK);
}

bool OXTInterfaceStringCouldBeStack(OXTStringRef p_string)
{
    // Check if it could be a binary stack
    uindex_t t_offset;
    if (OXTStringFirstIndexOf(p_string,
                             OXTSTR(kOXTStackFileMetaCardSignature), 0,
                             kOXTCompareExact, t_offset) ||
        (OXTStringGetLength(p_string) > 8 &&
         OXTStringBeginsWithCString(p_string, (const char_t *)"REVO",
                                  kOXTCompareExact)))
        return true;

    //Here we check whether it is very likely that the string is a UTF-8
    //encoded script-only stack and not a name. Any UTF-8 encoded script-only
    //stack with BOM will start with 'BOMscript "'. - i.e. have the 3 byte
    //BOM prefix and then 'script "'.
    const char_t k_utf8bom[] = { 0xEF, 0xBB, 0xBF, 's', 'c', 'r', 'i', 'p',
                                 't', ' ', '"', 0x00 };
    if (OXTStringGetLength(p_string) > 12 &&
        OXTStringBeginsWithCString(p_string, k_utf8bom, kOXTCompareExact))
        return true;

    // Check if it could be a script-only stack without BOM
    OXTScriptPoint sp(p_string);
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

void OXTInterfaceEvalSubstackOfStackByName(OXTExecContext& ctxt, OXTObjectPtr p_parent, OXTNameRef p_name, OXTObjectPtr& r_stack)
{
    OXTStack *t_stack;
	t_stack = static_cast<OXTStack *>(p_parent . object) -> findsubstackname(p_name);
    if (t_stack != nil)
    {
        r_stack . object = t_stack;
        r_stack . part_id = p_parent . part_id;
        return;
    }

    ctxt . LegacyThrow(EE_CHUNK_NOSTACK);
}

void OXTInterfaceEvalSubstackOfStackById(OXTExecContext& ctxt, OXTObjectPtr p_parent, uinteger_t p_id, OXTObjectPtr& r_stack)
{
    OXTStack *t_stack;
    t_stack = static_cast<OXTStack *>(p_parent . object) -> findsubstackid(p_id);
    
    if (t_stack != nil)
    {
        r_stack . object = t_stack;
        r_stack . part_id = p_parent . part_id;
        return;
    }

    ctxt . LegacyThrow(EE_CHUNK_NOSTACK);
}

void OXTInterfaceEvalAudioClipOfStackByOrdinal(OXTExecContext& ctxt, OXTObjectPtr p_stack, uinteger_t p_ordinal_type, OXTObjectPtr& r_clip)
{
    OXTObject *t_clip;
    t_clip = static_cast<OXTStack *>(p_stack . object) -> getAV((Chunk_term)p_ordinal_type, kOXTEmptyString, CT_AUDIO_CLIP);
    
    if (t_clip != nil)
    {
        r_clip . object = t_clip;
        r_clip . part_id = p_stack . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOOBJECT);
}

void OXTInterfaceEvalAudioClipOfStackById(OXTExecContext& ctxt, OXTObjectPtr p_stack, uinteger_t p_id, OXTObjectPtr& r_clip)
{
    OXTObject *t_clip;
    OXTStack *t_stack;
    
    t_stack = static_cast<OXTStack *>(p_stack . object);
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

void OXTInterfaceEvalAudioClipOfStackByName(OXTExecContext& ctxt, OXTObjectPtr p_stack, OXTNameRef p_name, OXTObjectPtr& r_clip)
{
    OXTObject *t_clip;
    t_clip = nil;
    
    OXTAudioClip *t_playing;
    t_playing = OXTAudioClip::getplaying();
    if (!static_cast<OXTStack *>(p_stack . object) -> getAVname(CT_AUDIO_CLIP, p_name, t_clip) &&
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

void OXTInterfaceEvalVideoClipOfStackByOrdinal(OXTExecContext& ctxt, OXTObjectPtr p_stack, uinteger_t p_ordinal_type, OXTObjectPtr& r_clip)
{
    OXTObject *t_clip;
    t_clip = static_cast<OXTStack *>(p_stack . object) -> getAV((Chunk_term)p_ordinal_type, kOXTEmptyString, CT_VIDEO_CLIP);
    
    if (t_clip != nil)
    {
        r_clip . object = t_clip;
        r_clip . part_id = p_stack . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOOBJECT);
}

void OXTInterfaceEvalVideoClipOfStackById(OXTExecContext& ctxt, OXTObjectPtr p_stack, uinteger_t p_id, OXTObjectPtr& r_clip)
{
    OXTObject *t_clip;
    OXTStack *t_stack;
    
    t_stack = static_cast<OXTStack *>(p_stack . object);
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

void OXTInterfaceEvalVideoClipOfStackByName(OXTExecContext& ctxt, OXTObjectPtr p_stack, OXTNameRef p_name, OXTObjectPtr& r_clip)
{
    OXTObject *t_clip;
    // AL-2014-05-27: [[ Bug 12517 ]] Set t_clip to nil otherwise it causes crash
    t_clip = nil;
    
    if (!static_cast<OXTStack *>(p_stack . object) -> getAVname(CT_VIDEO_CLIP, p_name, t_clip))
    {
        IO_cleanprocesses();
        t_clip = OXTPlayer::FindPlayerByName(p_name);
    }
    
    if (t_clip != nil)
    {
        r_clip . object = t_clip;
        r_clip . part_id = p_stack . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOOBJECT);
}

void OXTInterfaceEvalBackgroundOfStackByOrdinal(OXTExecContext& ctxt, OXTObjectPtr p_stack, Chunk_term p_ordinal_type, OXTObjectPtr& r_bg)
{
    OXTGroup *t_background;
    t_background = static_cast<OXTStack *>(p_stack . object) -> getbackgroundbyordinal(p_ordinal_type);
    
    if (t_background != nil)
    {
        r_bg . object = t_background;
        r_bg . part_id = p_stack . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOBACKGROUND);
}

void OXTInterfaceEvalBackgroundOfStackById(OXTExecContext& ctxt, OXTObjectPtr p_stack, uinteger_t p_id, OXTObjectPtr& r_bg)
{
    OXTGroup *t_background;
    t_background =  static_cast<OXTStack *>(p_stack . object) -> getbackgroundbyid(p_id);
    
    if (t_background != nil)
    {
        r_bg . object = t_background;
        r_bg . part_id = p_stack . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOBACKGROUND);
}

void OXTInterfaceEvalBackgroundOfStackByName(OXTExecContext& ctxt, OXTObjectPtr p_stack, OXTNameRef p_name, OXTObjectPtr& r_bg)
{
    OXTGroup *t_background;
    t_background = static_cast<OXTStack *>(p_stack . object) -> getbackgroundbyname(p_name);
    
    if (t_background != nil)
    {
        r_bg . object = t_background;
        r_bg . part_id = p_stack . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOBACKGROUND);
}

// OXT-Beyond: the stack of "card ... of background ...", with the id of the
// background as its part_id (0, for all cards, when it has no such background).
// The stack itself is told only while it looks for the card, in
// OXTInterfaceEvalCardOfBackground...: a function in the rest of the chunk counts
// cards too, and when it ends in an error nobody looks for the card any more.
void OXTInterfaceEvalStackWithBackgroundByOrdinal(OXTExecContext& ctxt, OXTObjectPtr p_stack, Chunk_term p_ordinal_type, OXTObjectPtr& r_stack)
{
    OXTGroup *t_background;
    OXTStack *t_stack;
    t_stack =  static_cast<OXTStack *>(p_stack . object);
    t_background = t_stack -> getbackgroundbyordinal(p_ordinal_type);
    
    r_stack . object = t_stack;
    r_stack . part_id = t_background != nil ? t_background -> getid() : 0;
}

void OXTInterfaceEvalStackWithBackgroundById(OXTExecContext& ctxt, OXTObjectPtr p_stack, uinteger_t p_id, OXTObjectPtr& r_stack)
{
    OXTGroup *t_background;
    OXTStack *t_stack;
    t_stack =  static_cast<OXTStack *>(p_stack . object);
    t_background = t_stack -> getbackgroundbyid(p_id);
    
    r_stack . object = t_stack;
    r_stack . part_id = t_background != nil ? t_background -> getid() : 0;
}

void OXTInterfaceEvalStackWithBackgroundByName(OXTExecContext& ctxt, OXTObjectPtr p_stack, OXTNameRef p_name, OXTObjectPtr& r_stack)
{
    OXTGroup *t_background;
    OXTStack *t_stack;
    t_stack =  static_cast<OXTStack *>(p_stack . object);
    t_background = t_stack -> getbackgroundbyname(p_name);
    
    r_stack . object = t_stack;
    r_stack . part_id = t_background != nil ? t_background -> getid() : 0;
}

void OXTInterfaceEvalCardOfStackByOrdinal(OXTExecContext& ctxt, OXTObjectPtr p_stack, bool p_marked, Chunk_term p_ordinal_type, OXTObjectPtr& r_card)
{
    OXTCard *t_card;
    
    if (p_ordinal_type == CT_RECENT)
        t_card = OXTRecentCardsGetPrevious();
    else
    {
        OXTStack *t_stack;
        t_stack = static_cast<OXTStack *>(p_stack . object);
        if (p_marked)
            t_stack -> setmark();
        t_card = t_stack -> getchild(p_ordinal_type, kOXTEmptyString, CT_CARD);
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

void OXTInterfaceEvalThisCardOfStack(OXTExecContext& ctxt, OXTObjectPtr p_stack, OXTObjectPtr& r_card)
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
    
    OXTInterfaceEvalCardOfStackByOrdinal(ctxt, p_stack, false, CT_THIS, r_card);
}

void OXTInterfaceEvalCardOfStackById(OXTExecContext& ctxt, OXTObjectPtr p_stack, bool p_marked, uinteger_t p_id, OXTObjectPtr& r_card)
{
    OXTCard *t_card;
    OXTStack *t_stack;
    t_stack = static_cast<OXTStack *>(p_stack . object);
    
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

void OXTInterfaceEvalCardOfStackByName(OXTExecContext& ctxt, OXTObjectPtr p_stack, bool p_marked, OXTNameRef p_name, OXTObjectPtr& r_card)
{
    if (OXTStringIsEqualToCString(OXTNameGetString(p_name), "window", kOXTCompareExact))
    {
        OXTInterfaceEvalThisCardOfStack(ctxt, p_stack, r_card);
        return;
    }
    
    OXTCard *t_card;
    OXTStack *t_stack;
    t_stack = static_cast<OXTStack *>(p_stack . object);
    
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

void OXTInterfaceEvalCardOfBackgroundByOrdinal(OXTExecContext& ctxt, OXTObjectPtr p_stack_with_background, bool p_marked, Chunk_term p_ordinal_type, OXTObjectPtr& r_card)
{
    OXTCard *t_card;
    t_card = nil;
    
    if (p_ordinal_type == CT_RECENT)
        t_card = OXTRecentCardsGetPrevious();
    else
    {
        OXTStack *t_stack;
        t_stack = static_cast<OXTStack *>(p_stack_with_background . object);
        
        if (t_stack != nil)
        {
            OXTObjectPtr t_objptr;
            t_objptr . object = t_stack;
            t_objptr . part_id = 0;
            t_stack -> setbackground(p_stack_with_background . part_id);
            OXTInterfaceEvalCardOfStackByOrdinal(ctxt, t_objptr, p_marked, p_ordinal_type, r_card);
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

void OXTInterfaceEvalCardOfBackgroundById(OXTExecContext& ctxt, OXTObjectPtr p_stack_with_background, bool p_marked, uinteger_t p_id, OXTObjectPtr& r_card)
{
    OXTStack *t_stack;
    t_stack = static_cast<OXTStack *>(p_stack_with_background . object);
    
    if (t_stack != nil)
    {
        OXTObjectPtr t_objptr;
        t_objptr . object = t_stack;
        t_objptr . part_id = 0;
        t_stack -> setbackground(p_stack_with_background . part_id);
        OXTInterfaceEvalCardOfStackById(ctxt, t_objptr, p_marked, p_id, r_card);
        t_stack -> clearbackground();
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOCARD);
}

void OXTInterfaceEvalCardOfBackgroundByName(OXTExecContext& ctxt, OXTObjectPtr p_stack_with_background, bool p_marked, OXTNameRef p_name, OXTObjectPtr& r_card)
{
    OXTStack *t_stack;
    t_stack = static_cast<OXTStack *>(p_stack_with_background . object);
    
    if (t_stack != nil)
    {
        OXTObjectPtr t_objptr;
        t_objptr . object = t_stack;
        t_objptr . part_id = 0;
        t_stack -> setbackground(p_stack_with_background . part_id);
        OXTInterfaceEvalCardOfStackByName(ctxt, t_objptr, p_marked, p_name, r_card);
        t_stack -> clearbackground();
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOCARD);
}

void OXTInterfaceEvalGroupOfCardByOrdinal(OXTExecContext& ctxt, OXTObjectPtr p_card, Chunk_term p_parent_type, Chunk_term p_ordinal_type, OXTObjectPtr& r_group)
{
    OXTControl *t_group;
    t_group = static_cast<OXTCard *>(p_card . object) -> getchildbyordinal(p_ordinal_type, CT_GROUP, p_parent_type);
    
    if (t_group != nil)
    {
        r_group . object = t_group;
        r_group . part_id = p_card . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOBACKGROUND);
}

void OXTInterfaceEvalGroupOfCardById(OXTExecContext& ctxt, OXTObjectPtr p_card, Chunk_term p_parent_type, uinteger_t p_id, OXTObjectPtr& r_group)
{
    OXTControl *t_group;
    t_group = static_cast<OXTCard *>(p_card . object) -> getchildbyid(p_id, CT_GROUP, p_parent_type);
    
    if (t_group != nil)
    {
        r_group . object = t_group;
        r_group . part_id = p_card . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOBACKGROUND);
}


void OXTInterfaceEvalGroupOfCardByName(OXTExecContext& ctxt, OXTObjectPtr p_card, Chunk_term p_parent_type, OXTNameRef p_name, OXTObjectPtr& r_group)
{
    OXTControl *t_group;
    t_group = static_cast<OXTCard *>(p_card . object) -> getchildbyname(p_name, CT_GROUP, p_parent_type);
    
    if (t_group != nil)
    {
        r_group . object = t_group;
        r_group . part_id = p_card . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOBACKGROUND);
}

void OXTInterfaceEvalGroupOfCardOrStackById(OXTExecContext& ctxt, OXTObjectPtr p_card, Chunk_term p_parent_type, uinteger_t p_id, OXTObjectPtr& r_group)
{
    OXTControl *t_group;
    uinteger_t t_part_id;
    OXTCard *t_card;
    t_card = static_cast<OXTCard *>(p_card . object);
    
    t_group = t_card -> getchildbyid(p_id, CT_GROUP, p_parent_type);
    
    if (t_group == nil)
    {
        OXTStack *t_stack;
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
static OXTGroup *OXTInterfaceGetParentGroup(OXTObjectPtr p_group)
{
    if (p_group . object -> gettype() != CT_GROUP)
        return nil;
    
    return static_cast<OXTGroup *>(p_group . object);
}

void OXTInterfaceEvalGroupOfGroupByOrdinal(OXTExecContext& ctxt, OXTObjectPtr p_group, Chunk_term p_ordinal_type, OXTObjectPtr& r_group)
{
    OXTGroup *t_parent;
    t_parent = OXTInterfaceGetParentGroup(p_group);
    
    OXTControl *t_group;
    t_group = t_parent != nil ? t_parent -> getchildbyordinal(p_ordinal_type, CT_GROUP) : nil;
    
    if (t_group != nil)
    {
        r_group . object = t_group;
        r_group . part_id = p_group . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOBACKGROUND);
}

void OXTInterfaceEvalGroupOfGroupById(OXTExecContext& ctxt, OXTObjectPtr p_group, uinteger_t p_id, OXTObjectPtr& r_group)
{
    OXTGroup *t_parent;
    t_parent = OXTInterfaceGetParentGroup(p_group);
    
    OXTControl *t_group;
    t_group = t_parent != nil ? t_parent -> getchildbyid(p_id, CT_GROUP) : nil;
    
    if (t_group != nil)
    {
        r_group . object = t_group;
        r_group . part_id = p_group . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOBACKGROUND);
}

void OXTInterfaceEvalGroupOfGroupByName(OXTExecContext& ctxt, OXTObjectPtr p_group, OXTNameRef p_name, OXTObjectPtr& r_group)
{
    OXTGroup *t_parent;
    t_parent = OXTInterfaceGetParentGroup(p_group);
    
    OXTControl *t_group;
    t_group = t_parent != nil ? t_parent -> getchildbyname(p_name, CT_GROUP) : nil;
    
    if (t_group != nil)
    {
        r_group . object = t_group;
        r_group . part_id = p_group . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOBACKGROUND);
}

void OXTInterfaceEvalMenubarAsObject(OXTExecContext& ctxt, OXTObjectPtr& r_menubar)
{
    OXTGroup *t_menubar;
    t_menubar = OXTMenusGetMenubarInUse();
    if (t_menubar != nil)
    {
        r_menubar . object = t_menubar;
        r_menubar . part_id = 0;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOBACKGROUND);
}

void OXTInterfaceEvalObjectOfGroupByOrdinal(OXTExecContext& ctxt, OXTObjectPtr p_group, Chunk_term p_object_type, Chunk_term p_ordinal_type, OXTObjectPtr& r_object)
{
    OXTObject *t_object;
    t_object = static_cast<OXTGroup *>(p_group.  object) -> getchildbyordinal(p_ordinal_type, p_object_type);
    
    if (t_object != nil)
    {
        r_object . object = t_object;
        r_object . part_id = p_group . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOOBJECT);
}

void OXTInterfaceEvalObjectOfGroupById(OXTExecContext& ctxt, OXTObjectPtr p_group, Chunk_term p_object_type, uinteger_t p_id, OXTObjectPtr& r_object)
{
    OXTObject *t_object;
    t_object = static_cast<OXTGroup *>(p_group.  object) -> getchildbyid(p_id, p_object_type);
    
    if (t_object != nil)
    {
        r_object . object = t_object;
        r_object . part_id = p_group . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOOBJECT);
}

void OXTInterfaceEvalObjectOfGroupByName(OXTExecContext& ctxt, OXTObjectPtr p_group, Chunk_term p_object_type, OXTNameRef p_name, OXTObjectPtr& r_object)
{
    OXTObject *t_object;
    t_object = static_cast<OXTGroup *>(p_group.  object) -> getchildbyname(p_name, p_object_type);
    
    if (t_object != nil)
    {
        r_object . object = t_object;
        r_object . part_id = p_group . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOOBJECT);
}

void OXTInterfaceEvalObjectOfCardByOrdinal(OXTExecContext& ctxt, OXTObjectPtr p_card, Chunk_term p_object_type, Chunk_term p_parent_type, Chunk_term p_ordinal_type, OXTObjectPtr& r_object)
{
    OXTObject *t_object;
    t_object = static_cast<OXTCard *>(p_card . object) -> getchildbyordinal(p_ordinal_type, p_object_type, p_parent_type);
    
    if (t_object != nil)
    {
        r_object . object = t_object;
        r_object . part_id = p_card . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOOBJECT);
}

void OXTInterfaceEvalObjectOfCardById(OXTExecContext& ctxt, OXTObjectPtr p_card, Chunk_term p_object_type, Chunk_term p_parent_type, uinteger_t p_id, OXTObjectPtr& r_object)
{
    OXTObject *t_object;
    t_object = static_cast<OXTCard *>(p_card . object) -> getchildbyid(p_id, p_object_type, p_parent_type);
    
    if (t_object != nil)
    {
        r_object . object = t_object;
        r_object . part_id = p_card . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOOBJECT);
}

void OXTInterfaceEvalObjectOfCardOrStackById(OXTExecContext& ctxt, OXTObjectPtr p_card, Chunk_term p_object_type, Chunk_term p_parent_type, uinteger_t p_id, OXTObjectPtr& r_object)
{
    OXTObject *t_object;
    uinteger_t t_part_id;
    OXTCard *t_card;
    t_card = static_cast<OXTCard *>(p_card . object);
    
    t_object = t_card -> getchildbyid(p_id, p_object_type, p_parent_type);
    
    if (t_object == nil)
    {
        OXTStack *t_stack;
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

void OXTInterfaceEvalObjectOfCardByName(OXTExecContext& ctxt, OXTObjectPtr p_card, Chunk_term p_object_type, Chunk_term p_parent_type, OXTNameRef p_name, OXTObjectPtr& r_object)
{
    OXTObject *t_object;
    t_object = static_cast<OXTCard *>(p_card . object) -> getchildbyname(p_name, p_object_type, p_parent_type);
    
    if (t_object != nil)
    {
        r_object . object = t_object;
        r_object . part_id = p_card . part_id;
        return;
    }
    
    ctxt . LegacyThrow(EE_CHUNK_NOOBJECT);
}

void OXTInterfaceEvalStackOfObject(OXTExecContext& ctxt, OXTObjectPtr p_object, OXTObjectPtr& r_object)
{
    if (p_object . object -> gettype() == CT_STACK)
    {
        r_object . object = p_object . object;
        r_object . part_id = p_object . part_id;
        return;
    }
    
    OXTCard *t_card;
    t_card = p_object . object -> getcard();
    
    r_object . object = t_card -> getstack();
    r_object . part_id = p_object . part_id;
}

// OXT-Beyond: the same for an object that a chunk starts with ("card 1 of tGroup")
void OXTInterfaceEvalStackWithOptionalBackground(OXTExecContext& ctxt, OXTObjectPtr p_object, OXTObjectPtr& r_object)
{
    if (p_object . object -> gettype() == CT_GROUP)
    {
        OXTStack *sptr;
        OXTGroup *bptr;
        bptr = static_cast<OXTGroup *>(p_object . object);
        sptr = bptr -> getcard() -> getstack();
        r_object . object = sptr;
        r_object . part_id = bptr -> getid();
        return;
    }
    else if (p_object . object -> gettype() == CT_CARD)
    {
        r_object . object = p_object . object -> getstack();
        r_object . part_id = 0;
        return;
    }

    r_object . object = p_object . object;
    r_object . part_id = 0;
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceMarkObject(OXTExecContext& ctxt, OXTObjectPtr p_object, Boolean wholechunk, OXTMarkedText& r_mark)
{
    if (p_object . object -> gettype() == CT_FIELD || p_object . object -> gettype() == CT_BUTTON)
    {
        r_mark . text = nil;
        p_object . object -> getstringprop(ctxt, p_object . part_id, P_TEXT, False, (OXTStringRef &)r_mark . text);
        // (There is none if there was no memory for it)
        if (ctxt . HasError() || r_mark . text == nil)
            r_mark . text = OXTValueRetain(kOXTEmptyString);
        
        r_mark . start = 0;
        r_mark . finish = OXTStringGetLength((OXTStringRef)r_mark . text);
        // SN-2014-09-03: [[ Bug 13314 ]] OXTMarkedText::changed updated to store the number of chars appended
        r_mark . changed = 0;
    	return;
    }
    // AL-2014-08-04: [[ Bug 13081 ]] Prevent crash when evaluating non-container chunk
    r_mark . text = OXTValueRetain(kOXTEmptyString);
    r_mark . start = r_mark . finish = 0;
}

void OXTInterfaceMarkContainer(OXTExecContext& ctxt, OXTObjectPtr p_container, Boolean wholechunk, OXTMarkedText& r_mark)
{
    switch (p_container . object -> gettype())
    {
        case CT_FIELD:
        case CT_BUTTON:
            OXTInterfaceMarkObject(ctxt, p_container, wholechunk, r_mark);
            return;
        case CT_IMAGE:
        case CT_AUDIO_CLIP:
        case CT_VIDEO_CLIP:
            r_mark . text = nil;
            p_container . object -> getstringprop(ctxt, p_container . part_id, P_TEXT, False, (OXTStringRef &)r_mark . text);
            // (a clip has no text)
            if (ctxt . HasError() || r_mark . text == nil)
                r_mark . text = OXTValueRetain(kOXTEmptyString);
            r_mark . start = 0;
            r_mark . finish = OXTStringGetLength((OXTStringRef)r_mark . text);
            return;
        default:
            break;
    }
    
    // AL-2014-08-04: [[ Bug 13081 ]] Prevent crash when evaluating non-container chunk
    r_mark . text = OXTValueRetain(kOXTEmptyString);
    r_mark . start = r_mark . finish = 0;
    ctxt . LegacyThrow(EE_CHUNK_OBJECTNOTCONTAINER);
}

void OXTInterfaceMarkFunction(OXTExecContext& ctxt, OXTObjectPtr p_object, Functions p_function, bool p_whole_chunk, OXTMarkedText& r_mark)
{
    if (p_object . object -> gettype() != CT_FIELD)
    {
        // AL-2014-08-04: [[ Bug 13081 ]] Prevent crash when evaluating non-container chunk
        r_mark . text = OXTValueRetain(kOXTEmptyString);
        return;
    }
    
    OXTInterfaceMarkObject(ctxt, p_object, p_whole_chunk, r_mark);
    
    OXTField *t_field;
    t_field = (OXTField *)p_object . object;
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
            [[fallthrough]];
        case F_CLICK_CHUNK:
        case F_CLICK_TEXT:
            wholeline = False;
            [[fallthrough]];
        case F_CLICK_LINE:
            if (!t_field->locmark(wholeline, wholeword, True, True, p_whole_chunk, start, end))
                start = end = 0;
            break;
        case F_FOUND_CHUNK:
        case F_FOUND_TEXT:
            wholeline = False;
            [[fallthrough]];
        case F_FOUND_LINE:
            if (!t_field->foundmark(wholeline, p_whole_chunk, start, end))
                start = end = 0;
            break;
        case F_SELECTED_CHUNK:
        case F_SELECTED_TEXT:
            wholeline = False;
            [[fallthrough]];
        case F_SELECTED_LINE:
            if (!t_field->selectedmark(wholeline, start, end, False))
                start = end = 0;
            break;
        case F_MOUSE_CHAR_CHUNK:
            wholeword = False;
            [[fallthrough]];
        case F_MOUSE_CHUNK:
        case F_MOUSE_TEXT:
            wholeline = False;
            [[fallthrough]];
        case F_MOUSE_LINE:
            if (!t_field->locmark(wholeline, wholeword, False, True, p_whole_chunk, start, end))
                start = end = 0;
            break;
        case F_DROP_CHUNK:
            start = end = OXTDragDropGetDropIndex();
            break;
        default:
            start = 0;
            end = t_field->getpgsize(NULL);
            break;
	}
    
    r_mark . start = start;
    r_mark . finish = end;
}

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecMarkCard(OXTExecContext& ctxt, OXTObjectPtr t_object)
{
    t_object . object -> setboolprop(ctxt, t_object . part_id, P_MARKED, false, true);
}

void OXTInterfaceExecUnmarkCard(OXTExecContext& ctxt, OXTObjectPtr t_object)
{
    t_object . object -> setboolprop(ctxt, t_object . part_id, P_MARKED, false, false);
}

void OXTInterfaceExecMarkCardsConditional(OXTExecContext& ctxt, OXTExpression *p_where)
{
    OXTDefaultStackGet() -> mark(ctxt, p_where, true);
}

void OXTInterfaceExecMarkAllCards(OXTExecContext& ctxt)
{
    OXTDefaultStackGet() -> mark(ctxt, nil, true);
}

void OXTInterfaceExecUnmarkCardsConditional(OXTExecContext& ctxt, OXTExpression *p_where)
{
    OXTDefaultStackGet() -> mark(ctxt, p_where, false);
}

void OXTInterfaceExecUnmarkAllCards(OXTExecContext& ctxt)
{
    OXTDefaultStackGet() -> mark(ctxt, nil, false);
}

void OXTInterfaceExecMarkFind(OXTExecContext& ctxt, Find_mode p_mode, OXTStringRef p_needle, OXTChunk *p_field)
{
    OXTDefaultStackGet() -> markfind(ctxt, p_mode, p_needle, p_field, true);
}

void OXTInterfaceExecUnmarkFind(OXTExecContext& ctxt, Find_mode p_mode, OXTStringRef p_needle, OXTChunk *p_field)
{
    OXTDefaultStackGet() -> markfind(ctxt, p_mode, p_needle, p_field, false);
}

////////////////////////////////////////////////////////////////////////////////

// The card of what a chunk has found. While a group is edited, the card that shows what
// is in it has the id of the card that was there before
static OXTCard *OXTInterfaceGetCardOf(const OXTObjectPtr& p_object)
{
	OXTStack *t_stack;
	t_stack = p_object . object -> getstack();
	OXTCard *t_card;
	t_card = t_stack -> getcard(p_object . part_id);
	if (t_stack -> isediting() && t_card == t_stack -> getcurcard())
	{
		OXTObject *t_owner;
		t_owner = p_object . object;
		while (t_owner != nil && t_owner -> gettype() >= CT_GROUP)
			t_owner = t_owner -> getparent();
		if (t_owner != nil && t_owner -> gettype() == CT_CARD && t_owner -> getid() == t_card -> getid())
			return static_cast<OXTCard *>(t_owner);
	}
	return t_card;
}

// What a control is in, on a card. A group that several cards share has the card that
// shows it for its parent, or the stack, also when it is in another group. One that is
// not on this card is on its parent, or on no card that is known: then it is the stack
static OXTObject *OXTInterfaceGetOwnerOnCard(OXTObject *p_control, OXTCard *p_card)
{
	if (p_card -> getobjptrforcontrol(static_cast<OXTControl *>(p_control)) != nil)
		return p_card;
	if (p_control -> gettype() == CT_GROUP && static_cast<OXTGroup *>(p_control) -> isshared())
	{
		OXTGroup *t_group;
		t_group = p_control -> getstack() -> getgroupwith(static_cast<OXTControl *>(p_control));
		if (t_group != nil)
			return t_group;
	}
	OXTObject *t_parent;
	t_parent = p_control -> getparent();
	if (t_parent -> gettype() == CT_CARD &&
	    static_cast<OXTCard *>(t_parent) -> getobjptrforcontrol(static_cast<OXTControl *>(p_control)) == nil)
		return p_control -> getstack();
	return t_parent;
}

void OXTInterfaceDoRelayer(OXTExecContext& ctxt, int p_relation, OXTObjectPtr p_source, OXTObjectPtr p_target)
{
    // Fetch the card of the source.
	OXTCard *t_card;
	t_card = OXTInterfaceGetCardOf(p_source);
    
    
	// Ensure the source object is a control (group etc.). It has to be on
	// something, as a target that is a control has: a template object is not, nor
	// is a group that a function in the statement has ungrouped
	if (p_source . object -> gettype() < CT_GROUP || p_source . object -> getparent() == nil ||
		(p_source . object -> gettype() == CT_GROUP && static_cast<OXTGroup *>(p_source . object) -> isungrouped()))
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
    
	// Make sure source and target objects are on the same card, and it is there.
	if (p_source . object -> getstack() != p_target . object -> getstack() ||
		t_card == nil || t_card != OXTInterfaceGetCardOf(p_target))
	{
		ctxt . LegacyThrow(EE_RELAYER_CARDNOTSAME);
		return;
	}
    
	// Next resolve everything in terms of before.
	OXTObject *t_new_owner;
	OXTControl *t_new_target;
	if (p_relation == RR_FRONT || p_relation == RR_BACK)
	{
		// The new owner is just the target.
		t_new_owner = p_target . object;
        
		if (t_new_owner -> gettype() == CT_CARD)
		{
			OXTObjptr *t_ptrs;
			t_ptrs = static_cast<OXTCard *>(t_new_owner) -> getobjptrs();
			if (t_ptrs != nil && p_relation == RR_BACK)
				t_new_target = t_ptrs -> getref();
			else
				t_new_target = nil;
		}
		else
		{
			OXTControl *t_controls;
			t_controls = static_cast<OXTGroup *>(t_new_owner) -> getcontrols();
			if (t_controls != nil && p_relation == RR_BACK)
				t_new_target = t_controls;
			else
				t_new_target = nil;
		}
	}
	else
	{
		// The new owner is the owner of the target.
		t_new_owner = OXTInterfaceGetOwnerOnCard(p_target . object, t_card);

		// (There is no place beside a background that is on no card)
		if (t_new_owner -> gettype() == CT_STACK)
		{
			ctxt . LegacyThrow(EE_RELAYER_CARDNOTSAME);
			return;
		}
        
		if (t_new_owner -> gettype() == CT_CARD)
		{
			// (A background can be on another card than the one the stack is at)
			OXTObjptr *t_target_objptr;
			t_target_objptr = static_cast<OXTCard *>(t_new_owner) -> getobjptrforcontrol(static_cast<OXTControl *>(p_target . object));
            
			OXTObjptr *t_ptrs;
			t_ptrs = static_cast<OXTCard *>(t_new_owner) -> getobjptrs();
			if (p_relation == RR_AFTER)
				t_new_target = t_target_objptr -> next() != t_ptrs ? t_target_objptr -> next() -> getref() : nil;
			else
				t_new_target = static_cast<OXTControl *>(p_target . object);
		}
		else
		{
			OXTControl *t_controls;
			t_controls = static_cast<OXTGroup *>(t_new_owner) -> getcontrols();
			if (p_relation == RR_AFTER)
				t_new_target = p_target . object -> next() != t_controls ? static_cast<OXTControl *>(p_target . object -> next()) : nil;
			else
				t_new_target = static_cast<OXTControl *>(p_target . object);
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
	OXTObject *t_owner;
	t_owner = OXTInterfaceGetOwnerOnCard(p_source . object, t_card);
	if (t_new_owner == t_owner)
	{
		t_new_owner -> relayercontrol(static_cast<OXTControl *>(p_source . object), t_new_target);
        
		// MW-2013-04-29: [[ Bug 10861 ]] Make sure we trigger a property update as 'layer'
		//   is changing.
		p_source . object -> signallisteners(P_LAYER);
        
		if (t_card -> getstack() == OXTInputGetMouseStack() && OXTU_point_in_rect(p_source . object->getrect(), OXTInputGetMouseX(), OXTInputGetMouseY()))
			t_card -> mfocus(OXTInputGetMouseX(), OXTInputGetMouseY());
	}
	else
	{
		// As we call handlers that might invoke messages, we need to take
		// object handles here.
		OXTObjectHandle t_source_handle, t_new_owner_handle, t_new_target_handle;
		t_source_handle = p_source . object -> GetHandle();
		t_new_owner_handle = t_new_owner -> GetHandle();
		t_new_target_handle = t_new_target != nil ? t_new_target : nil;

		// Make sure we remove focus from the control.
		// Note: Unlike KFOCUSED, the MFOCUSED flag is only set on the focused
		// control and its (control) ancestors *not* the card.
		OXTObjectHandle t_kfocused_handle = nil;
		bool t_was_mfocused, t_was_kfocused;
		t_was_mfocused = t_source_handle -> getstate(CS_MFOCUSED) == True;
		t_was_kfocused = t_card -> getstate(CS_KFOCUSED) == True;
		if (t_was_mfocused)
			t_card -> munfocus();
		if (t_was_kfocused)
		{
			// keep note of which object had key focus before the relayering
			OXTControl *t_kfocused = t_card->getkfocused();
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
		      OXTInterfaceGetOwnerOnCard(t_new_target, t_card) == t_new_owner)))
		{
			t_owner = OXTInterfaceGetOwnerOnCard(p_source . object, t_card);
			t_owner -> relayercontrol_remove(static_cast<OXTControl *>(p_source . object));
			t_new_owner -> relayercontrol_insert(static_cast<OXTControl *>(p_source . object), t_new_target);

			// (On a card that is not open, one of the two can be a group that the
			// open card shows as well)
			// (What is on no card is closed)
			uint2 t_opened;
			t_opened = t_owner -> gettype() == CT_STACK ? p_source . object -> getopened() : t_owner -> getopened();
			for (; t_opened < t_new_owner -> getopened(); t_opened++)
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
			t_card->kfocusset(static_cast<OXTControl*>(t_kfocused_handle.Get()));
		if (t_was_mfocused)
			t_card -> mfocus(OXTInputGetMouseX(), OXTInputGetMouseY());
	}
    
	if (t_success)
        return;
    
    ctxt . Throw();
}

void OXTInterfaceExecRelayer(OXTExecContext& ctxt, int p_relation, OXTObjectPtr p_source, uinteger_t p_layer)
{
    OXTObjectPtr t_target;
    OXTCard *t_card = p_source . object -> getstack() -> getcard(p_source . part_id);
    if (t_card != nil)
        t_target . object = t_card -> getobjbylayer(p_layer);
    if (t_target . object == nil)
    {
        ctxt . LegacyThrow(EE_RELAYER_NOTARGET);
        return;
    }
    t_target. part_id = p_source . part_id;
    
    OXTInterfaceDoRelayer(ctxt, p_relation, p_source, t_target);
}

void OXTInterfaceExecRelayerRelativeToControl(OXTExecContext& ctxt, int p_relation, OXTObjectPtr p_source, OXTObjectPtr p_target)
{
    OXTInterfaceDoRelayer(ctxt, p_relation, p_source, p_target);
}

void OXTInterfaceExecRelayerRelativeToOwner(OXTExecContext& ctxt, int p_relation, OXTObjectPtr p_source)
{
    OXTObjectPtr t_target;
    t_target . object = p_source . object -> getparent();
    t_target . part_id = p_source . part_id;
    
    OXTInterfaceDoRelayer(ctxt, p_relation, p_source, t_target);
}

void OXTInterfaceExecResolveImageById(OXTExecContext& ctxt, OXTObject *p_object, uinteger_t p_id)
{
    OXTImage *t_found_image;
    t_found_image = p_object -> resolveimageid(p_id);
    
    OXTAutoStringRef t_long_id;
    
    if (t_found_image != nil)
    {
        
        t_found_image -> GetLongId(ctxt, 0, &t_long_id);
        if (!ctxt . HasError())
            ctxt . SetItToValue(*t_long_id);
    }
    else
        ctxt . SetItToEmpty();
}


void OXTInterfaceExecResolveImageByName(OXTExecContext& ctxt, OXTObject *p_object, OXTStringRef p_name)
{
    OXTImage *t_found_image;
    t_found_image = p_object -> resolveimagename(p_name);
    
    OXTAutoStringRef t_long_id;
    
    if (t_found_image != nil)
    {
        t_found_image -> GetLongId(ctxt, 0, &t_long_id);
        if (!ctxt . HasError())
            ctxt . SetItToValue(*t_long_id);
    }
    else
        ctxt . SetItToEmpty();
}

void OXTInterfaceGetPixelScale(OXTExecContext& ctxt, double &r_scale)
{
    // IM-2013-12-04: [[ PixelScale ]] Global property pixelScale returns the current pixel scale
    r_scale = OXTResGetPixelScale();
}

void OXTInterfaceSetPixelScale(OXTExecContext& ctxt, double p_scale)
{
	// IM-2013-12-04: [[ PixelScale ]] Enable setting of pixelScale to override default system value
	// IM-2013-12-06: [[ PixelScale ]] Remove handling of empty pixelScale - should always have a numeric value
    if (p_scale <= 0)
    {
        ctxt . LegacyThrow(EE_PROPERTY_BADPIXELSCALE);
        return;
    }
    
    // IM-2014-01-30: [[ HiDPI ]] It is an error to set the pixelScale on platforms that do not support this
    if (!OXTResPlatformCanSetPixelScale())
    {
        ctxt . LegacyThrow(EE_PROPERTY_PIXELSCALENOTSUPPORTED);
        return;
    }
    
    if (OXTResGetUsePixelScaling())
        OXTResSetPixelScale(p_scale);
}

void OXTInterfaceGetSystemPixelScale(OXTExecContext& ctxt, double &r_scale)
{
    // IM-2014-01-24: [[ HiDPI ]] systemPixelScale now returns the maximum scale on all displays
    r_scale = OXTscreen->getdisplays() . get_largest_scale();
}

void OXTInterfaceSetUsePixelScaling(OXTExecContext& ctxt, bool p_setting)
{
    // IM-2014-01-30: [[ HiDPI ]] It is an error to set the usePixelScale on platforms that do not support this
    if (!OXTResPlatformCanChangePixelScaling())
    {
        ctxt . LegacyThrow(EE_PROPERTY_USEPIXELSCALENOTSUPPORTED);
        return;
    }
    
    OXTResSetUsePixelScaling(p_setting);
}

void OXTInterfaceGetUsePixelScaling(OXTExecContext& ctxt, bool& r_setting)
{
    r_setting = OXTResGetUsePixelScaling();
}

void OXTInterfaceGetScreenPixelScale(OXTExecContext& ctxt, double& r_scale)
{
    double *t_scale;
    uindex_t t_count;
    OXTResListScreenPixelScales(false, t_count, t_scale);
    r_scale = *t_scale;
	OXTMemoryDeleteArray(t_scale);
}

void OXTInterfaceGetScreenPixelScales(OXTExecContext& ctxt, uindex_t& r_count, double*& r_scale)
{
    OXTResListScreenPixelScales(true, r_count, r_scale);
}
