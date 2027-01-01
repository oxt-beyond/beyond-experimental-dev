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

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"
#include "sysdefs.h"

#include "globals.h"
#include "lockmessages.h"
#include "object.h"
#include "stack.h"
#include "stack-window.h"
#include "cdata.h"
#include "objptr.h"
#include "field.h"
#include "object.h"
#include "button.h"
#include "card.h"
#include "card-host.h"
#include "exec.h"
#include "util.h"
#include "group.h"
#include "image.h"
#include "tilecache.h"

#include "dispatch.h"
#include "parentscript.h"
#include "stacklst.h"
#include "cardlst.h"
#include "redraw.h"
#include "external.h"

#include "exec-interface.h"
#include "osspec.h"
#include "stackfileformat.h"
#include "oxterror.h"
#include "interface-settings.h"

////////////////////////////////////////////////////////////////////////////////

OXTPropertyInfo OXTStack::kProperties[] =
{
	DEFINE_RW_OBJ_PROPERTY(P_FULLSCREEN, Bool, OXTStack, Fullscreen)
	DEFINE_RO_OBJ_PROPERTY(P_NUMBER, UInt16, OXTStack, Number)
	DEFINE_RO_OBJ_PROPERTY(P_LAYER, Int16, OXTStack, Layer)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_FILE_NAME, OptionalString, OXTStack, FileName)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_FILE_NAME, OptionalString, OXTStack, FileName)
	DEFINE_RW_OBJ_PROPERTY(P_SAVE_COMPRESSED, Bool, OXTStack, SaveCompressed)
	DEFINE_RW_OBJ_PROPERTY(P_CANT_ABORT, Bool, OXTStack, CantAbort)
	DEFINE_RW_OBJ_PROPERTY(P_CANT_DELETE, Bool, OXTStack, CantDelete)
	DEFINE_RW_OBJ_ENUM_PROPERTY(P_STYLE, InterfaceStackStyle, OXTStack, Style)
	DEFINE_RW_OBJ_PROPERTY(P_CANT_MODIFY, Bool, OXTStack, CantModify)
	DEFINE_RW_OBJ_PROPERTY(P_CANT_PEEK, Bool, OXTStack, CantPeek)
	DEFINE_RW_OBJ_PROPERTY(P_DESTROY_STACK, Bool, OXTStack, DestroyStack)
	DEFINE_RW_OBJ_PROPERTY(P_DESTROY_WINDOW, Bool, OXTStack, DestroyWindow)
    DEFINE_RW_OBJ_PROPERTY(P_DYNAMIC_PATHS, Bool, OXTStack, DynamicPaths)
	DEFINE_RW_OBJ_PROPERTY(P_ALWAYS_BUFFER, Bool, OXTStack, AlwaysBuffer)
	DEFINE_RW_OBJ_PROPERTY(P_LABEL, String, OXTStack, Label)
	DEFINE_RW_OBJ_PROPERTY(P_UNICODE_LABEL, BinaryString, OXTStack, UnicodeLabel)

	DEFINE_RW_OBJ_PROPERTY(P_CLOSE_BOX, Bool, OXTStack, CloseBox)
	DEFINE_RW_OBJ_PROPERTY(P_ZOOM_BOX, Bool, OXTStack, ZoomBox)
	DEFINE_RW_OBJ_PROPERTY(P_DRAGGABLE, Bool, OXTStack, Draggable)
	DEFINE_RW_OBJ_PROPERTY(P_COLLAPSE_BOX, Bool, OXTStack, CollapseBox)
	DEFINE_RW_OBJ_PROPERTY(P_LIVE_RESIZING, Bool, OXTStack, LiveResizing)
	DEFINE_RW_OBJ_PROPERTY(P_SYSTEM_WINDOW, Bool, OXTStack, SystemWindow)
	DEFINE_RW_OBJ_PROPERTY(P_METAL, Bool, OXTStack, Metal)
	DEFINE_RW_OBJ_PROPERTY(P_SHADOW, Bool, OXTStack, WindowShadow)
	DEFINE_RW_OBJ_PROPERTY(P_RESIZABLE, Bool, OXTStack, Resizable)

    // AL-2014-05-26: [[ Bug 12510 ]] Stack decoration synonyms not implemented in 7.0
    DEFINE_RW_OBJ_PROPERTY(P_MAXIMIZE_BOX, Bool, OXTStack, ZoomBox)
	DEFINE_RW_OBJ_PROPERTY(P_MINIMIZE_BOX, Bool, OXTStack, CollapseBox)
    
	DEFINE_RW_OBJ_PROPERTY(P_MIN_WIDTH, UInt16, OXTStack, MinWidth)
	DEFINE_RW_OBJ_PROPERTY(P_MAX_WIDTH, UInt16, OXTStack, MaxWidth)
	DEFINE_RW_OBJ_PROPERTY(P_MIN_HEIGHT, UInt16, OXTStack, MinHeight)
	DEFINE_RW_OBJ_PROPERTY(P_MAX_HEIGHT, UInt16, OXTStack, MaxHeight)

	DEFINE_RO_OBJ_PROPERTY(P_RECENT_NAMES, String, OXTStack, RecentNames)
	DEFINE_RO_OBJ_PROPERTY(P_RECENT_CARDS, String, OXTStack, RecentCards)

	DEFINE_RW_OBJ_PROPERTY(P_ICONIC, Bool, OXTStack, Iconic)
	DEFINE_RW_OBJ_PROPERTY(P_START_UP_ICONIC, Bool, OXTStack, StartUpIconic)
	DEFINE_RW_OBJ_PROPERTY(P_ICON, UInt16, OXTStack, Icon)

	DEFINE_RO_OBJ_PROPERTY(P_OWNER, OptionalString, OXTStack, Owner)
	DEFINE_RW_OBJ_PROPERTY(P_MAIN_STACK, String, OXTStack, MainStack)
	DEFINE_RW_OBJ_PROPERTY(P_SUBSTACKS, OptionalString, OXTStack, Substacks)

	DEFINE_RO_OBJ_PROPERTY(P_BACKGROUND_NAMES, String, OXTStack, BackgroundNames)
	DEFINE_RO_OBJ_PROPERTY(P_BACKGROUND_IDS, String, OXTStack, BackgroundIds)
	DEFINE_RO_OBJ_PROPERTY(P_SHARED_GROUP_NAMES, String, OXTStack, SharedGroupNames)
	DEFINE_RO_OBJ_PROPERTY(P_SHARED_GROUP_IDS, String, OXTStack, SharedGroupIds)
	DEFINE_RO_OBJ_LIST_PROPERTY(P_CARD_IDS, LinesOfLooseUInt, OXTStack, CardIds)
	DEFINE_RO_OBJ_LIST_PROPERTY(P_CARD_NAMES, LinesOfString, OXTStack, CardNames)

	DEFINE_RW_OBJ_PROPERTY(P_EDIT_BACKGROUND, Bool, OXTStack, EditBackground)
	DEFINE_RW_OBJ_PROPERTY(P_EXTERNALS, String, OXTStack, Externals)
	DEFINE_RO_OBJ_PROPERTY(P_EXTERNAL_COMMANDS, OptionalString, OXTStack, ExternalCommands)
	DEFINE_RO_OBJ_PROPERTY(P_EXTERNAL_FUNCTIONS, OptionalString, OXTStack, ExternalFunctions)
	DEFINE_RO_OBJ_PROPERTY(P_EXTERNAL_PACKAGES, OptionalString, OXTStack, ExternalPackages)

	DEFINE_RO_OBJ_PROPERTY(P_MODE, Int16, OXTStack, Mode)
	DEFINE_RW_OBJ_PROPERTY(P_WM_PLACE, Bool, OXTStack, WmPlace)
	DEFINE_RO_OBJ_PROPERTY(P_WINDOW_ID, UInt16, OXTStack, WindowId)
	DEFINE_RO_OBJ_PROPERTY(P_PIXMAP_ID, UInt16, OXTStack, PixmapId)
	DEFINE_RW_OBJ_PROPERTY(P_HC_ADDRESSING, Bool, OXTStack, HcAddressing)
	DEFINE_RO_OBJ_PROPERTY(P_HC_STACK, Bool, OXTStack, HcStack)
	DEFINE_RO_OBJ_PROPERTY(P_SIZE, UInt16, OXTStack, Size)
	DEFINE_RO_OBJ_PROPERTY(P_FREE_SIZE, UInt16, OXTStack, FreeSize)
	DEFINE_RW_OBJ_PROPERTY(P_LOCK_SCREEN, Bool, OXTStack, LockScreen)

	DEFINE_RW_OBJ_PROPERTY(P_STACK_FILES, String, OXTStack, StackFiles)
	DEFINE_RW_OBJ_PROPERTY(P_MENU_BAR, String, OXTStack, MenuBar)
	DEFINE_RW_OBJ_PROPERTY(P_EDIT_MENUS, Bool, OXTStack, EditMenus)
	DEFINE_RO_OBJ_PROPERTY(P_VSCROLL, Int32, OXTStack, VScroll)
	DEFINE_RO_OBJ_ENUM_PROPERTY(P_CHARSET, InterfaceCharset, OXTStack, Charset)
	DEFINE_RW_OBJ_PROPERTY(P_FORMAT_FOR_PRINTING, Bool, OXTStack, FormatForPrinting)

	DEFINE_RW_OBJ_NON_EFFECTIVE_CUSTOM_PROPERTY(P_LINK_COLOR, InterfaceNamedColor, OXTStack, LinkColor)
	DEFINE_RO_OBJ_EFFECTIVE_CUSTOM_PROPERTY(P_LINK_COLOR, InterfaceNamedColor, OXTStack, LinkColor)
	DEFINE_RW_OBJ_NON_EFFECTIVE_CUSTOM_PROPERTY(P_LINK_HILITE_COLOR, InterfaceNamedColor, OXTStack, LinkHiliteColor)
	DEFINE_RO_OBJ_EFFECTIVE_CUSTOM_PROPERTY(P_LINK_HILITE_COLOR, InterfaceNamedColor, OXTStack, LinkHiliteColor)
	DEFINE_RW_OBJ_NON_EFFECTIVE_CUSTOM_PROPERTY(P_LINK_VISITED_COLOR, InterfaceNamedColor, OXTStack, LinkVisitedColor)
	DEFINE_RO_OBJ_EFFECTIVE_CUSTOM_PROPERTY(P_LINK_VISITED_COLOR, InterfaceNamedColor, OXTStack, LinkVisitedColor)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_UNDERLINE_LINKS, OptionalBool, OXTStack, UnderlineLinks)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_UNDERLINE_LINKS, Bool, OXTStack, UnderlineLinks)

	DEFINE_RW_OBJ_PROPERTY(P_WINDOW_SHAPE, UInt32, OXTStack, WindowShape)
	DEFINE_RO_OBJ_PROPERTY(P_SCREEN, Int16, OXTStack, Screen)
	DEFINE_RW_OBJ_PROPERTY(P_CURRENT_CARD, OptionalString, OXTStack, CurrentCard)
	DEFINE_RW_OBJ_PROPERTY(P_MODIFIED_MARK, Bool, OXTStack, ModifiedMark)
	DEFINE_RW_OBJ_PROPERTY(P_ACCELERATED_RENDERING, Bool, OXTStack, AcceleratedRendering)

	DEFINE_RW_OBJ_ENUM_PROPERTY(P_COMPOSITOR_TYPE, InterfaceCompositorType, OXTStack, CompositorType)
	DEFINE_RW_OBJ_PROPERTY(P_COMPOSITOR_CACHE_LIMIT, OptionalUInt32, OXTStack, CompositorCacheLimit)
    DEFINE_RW_OBJ_PROPERTY(P_COMPOSITOR_TILE_SIZE, OptionalUInt32, OXTStack, CompositorTileSize)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_DEFER_SCREEN_UPDATES, Bool, OXTStack, DeferScreenUpdates)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_DEFER_SCREEN_UPDATES, Bool, OXTStack, DeferScreenUpdates)
    
    DEFINE_RW_OBJ_PROPERTY(P_IGNORE_MOUSE_EVENTS, Bool, OXTStack, IgnoreMouseEvents)

    // OXT-Beyond: HyperCard's message order for a stack imported from HyperCard
    DEFINE_RW_OBJ_PROPERTY(P_HYPERTALK_COMPATIBLE, Bool, OXTStack, HyperTalkCompatible)
    
    DEFINE_RW_OBJ_CUSTOM_PROPERTY(P_DECORATIONS, InterfaceDecoration, OXTStack, Decorations)

	DEFINE_UNAVAILABLE_OBJ_PROPERTY(P_SHOW_BORDER)
	DEFINE_UNAVAILABLE_OBJ_PROPERTY(P_BORDER_WIDTH)
	DEFINE_UNAVAILABLE_OBJ_PROPERTY(P_ENABLED)
	DEFINE_UNAVAILABLE_OBJ_PROPERTY(P_DISABLED)
	DEFINE_UNAVAILABLE_OBJ_PROPERTY(P_3D)
	DEFINE_UNAVAILABLE_OBJ_PROPERTY(P_LOCK_LOCATION)
	DEFINE_UNAVAILABLE_OBJ_PROPERTY(P_TOOL_TIP)
	// MW-2012-03-13: [[ UnicodeToolTip ]] Stacks don't have tooltips.
	DEFINE_UNAVAILABLE_OBJ_PROPERTY(P_UNICODE_TOOL_TIP)
	DEFINE_UNAVAILABLE_OBJ_PROPERTY(P_LAYER)
    
   	// IM-2013-09-23: [[ FullscreenMode ]] Add stack fullscreenMode property
    DEFINE_RW_OBJ_ENUM_PROPERTY(P_FULLSCREENMODE, InterfaceStackFullscreenMode, OXTStack, FullscreenMode)
    
    DEFINE_RW_OBJ_PROPERTY(P_KEY, Any, OXTStack, Key)
    DEFINE_RW_OBJ_PROPERTY(P_PASSWORD, Any, OXTStack, Password)
    
    // IM-2014-01-07: [[ StackScale ]] Add stack scalefactor property
    DEFINE_RW_OBJ_PROPERTY(P_SCALE_FACTOR, Double, OXTStack, ScaleFactor)
    
    // MERG-2015-08-31: [[ ScriptOnly ]] Add stack scriptOnly property
    DEFINE_RW_OBJ_PROPERTY(P_SCRIPT_ONLY, Bool, OXTStack, ScriptOnly)
    
    // MERG-2015-10-11: [[ DocumentFilename ]] Add stack documentFilename property
    DEFINE_RW_OBJ_PROPERTY(P_DOCUMENT_FILENAME, String, OXTStack, DocumentFilename)
	
	// IM-2016-02-26: [[ Bug 16244 ]] Add stack showInvisibles property
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_SHOW_INVISIBLES, OptionalBool, OXTStack, ShowInvisibleObjects)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_SHOW_INVISIBLES, Bool, OXTStack, ShowInvisibleObjects)
    
    DEFINE_RO_OBJ_PROPERTY(P_MIN_STACK_FILE_VERSION, String, OXTStack, MinStackFileVersion)
};

OXTObjectPropertyTable OXTStack::kPropertyTable =
{
	&OXTObject::kPropertyTable,
	sizeof(kProperties) / sizeof(kProperties[0]),
	&kProperties[0],
	nil,
};

////////////////////////////////////////////////////////////////////////////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceStackStyleElementInfo[] =
{	
	{ OXTmodelessstring, WM_MODELESS, false },
	{ OXTpalettestring, WM_PALETTE, false },
	{ OXTshadowstring, WM_PALETTE, false },
	{ OXTroundrectstring, WM_PALETTE, false },
	{ OXTmodalstring, WM_MODAL, false },
	{ OXTdialogstring, WM_MODAL, false },
	{ OXTmovablestring, WM_MODAL, false },
	{ OXTsheetstring, WM_SHEET, false },
	{ OXTdrawerstring, WM_DRAWER, true },
	{ OXTtoplevelstring, WM_TOP_LEVEL, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceStackStyleTypeInfo =
{
	"Interface.StackStyle",
	sizeof(_kOXTInterfaceStackStyleElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceStackStyleElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceCharsetElementInfo[] =
{	
	{ "ISO", 0, true },
	{ "MacOS", 1, true },
};

static OXTExecEnumTypeInfo _kOXTInterfaceCharsetTypeInfo =
{
	"Interface.Charset",
	sizeof(_kOXTInterfaceCharsetElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceCharsetElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceCompositorTypeElementInfo[] =
{
    { "", kOXTTileCacheCompositorNone, false },
	{ "none", kOXTTileCacheCompositorNone, true },
	{ "Software", kOXTTileCacheCompositorSoftware, false },
	{ "CoreGraphics", kOXTTileCacheCompositorCoreGraphics, false },
	{ "opengl", kOXTTileCacheCompositorOpenGL, false },
	{ "Static OpenGL", kOXTTileCacheCompositorStaticOpenGL, false },
	{ "Dynamic OpenGL", kOXTTileCacheCompositorDynamicOpenGL, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceCompositorTypeTypeInfo =
{
	"Interface.CompositorType",
	sizeof(_kOXTInterfaceCompositorTypeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceCompositorTypeElementInfo
};

//////////

struct OXTInterfaceDecoration
{
    bool has_decorations;
	uint2 decorations;
};

static void OXTInterfaceDecorationParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTInterfaceDecoration& r_output)
{
    // TODO
    uint2 decorations;
    decorations = WD_CLEAR;
    
    if (OXTStringIsEqualToCString(p_input, OXTdefaultstring, kOXTCompareCaseless))
        r_output . has_decorations = false;
    else
    {
        r_output . has_decorations = true;
        uint2 i1;
        if (OXTU_stoui2(p_input, i1))
            decorations = i1 | WD_WDEF;
        else
        {
			uindex_t t_start_pos, t_end_pos;
			t_end_pos = 0;
			while (t_end_pos < OXTStringGetLength(p_input))
			{
				t_start_pos = t_end_pos;
				// skip spaces at the beginning or after a comma (if any)
				OXTU_skip_spaces(p_input, t_start_pos);
				
				uindex_t t_comma;
				if (!OXTStringFirstIndexOfChar(p_input, ',', t_start_pos, kOXTCompareExact, t_comma))
					t_end_pos = OXTStringGetLength(p_input) + 1;
				else
					t_end_pos = t_comma + 1;

                OXTRange t_range = OXTRangeMakeMinMax(t_start_pos, t_end_pos - 1);
				if (OXTStringSubstringIsEqualTo(p_input, t_range, OXTSTR(OXTtitlestring), kOXTCompareCaseless))
				{
					decorations |= WD_TITLE;
					continue;
				}
				if (OXTStringSubstringIsEqualTo(p_input, t_range, OXTSTR(OXTmenustring), kOXTCompareCaseless))
				{
					decorations |= WD_MENU | WD_TITLE;
					continue;
				}
				if (OXTStringSubstringIsEqualTo(p_input, t_range, OXTSTR(OXTminimizestring), kOXTCompareCaseless))
				{
					decorations |= WD_MINIMIZE | WD_TITLE;
					continue;
				}
				if (OXTStringSubstringIsEqualTo(p_input, t_range, OXTSTR(OXTmaximizestring), kOXTCompareCaseless))
				{
					decorations |= WD_MAXIMIZE | WD_TITLE;
					continue;
				}
				if (OXTStringSubstringIsEqualTo(p_input, t_range, OXTSTR(OXTclosestring), kOXTCompareCaseless))
				{
					decorations |= WD_CLOSE | WD_TITLE;
					continue;
				}
				if (OXTStringSubstringIsEqualTo(p_input, t_range, OXTSTR(OXTmetalstring), kOXTCompareCaseless))
				{
					decorations |= WD_METAL; //metal can not have title
					continue;
				}
				if (OXTStringSubstringIsEqualTo(p_input, t_range, OXTSTR(OXTutilitystring), kOXTCompareCaseless))
				{
					decorations |= WD_UTILITY;
					continue;
				}
				if (OXTStringSubstringIsEqualTo(p_input, t_range, OXTSTR(OXTnoshadowstring), kOXTCompareCaseless))
				{
					decorations |= WD_NOSHADOW;
					continue;
				}
				if (OXTStringSubstringIsEqualTo(p_input, t_range, OXTSTR(OXTforcetaskbarstring), kOXTCompareCaseless))
				{
					decorations |= WD_FORCETASKBAR;
					continue;
				}
				ctxt . LegacyThrow(EE_STACK_BADDECORATION);
				return;
            }
        }
    }
    r_output . decorations = decorations;
}

static void OXTInterfaceDecorationFormat(OXTExecContext& ctxt, const OXTInterfaceDecoration& p_input, OXTStringRef& r_output)
{

    if (p_input . has_decorations)
    {
        if (p_input . decorations & WD_WDEF)
        {
            if (OXTStringFormat(r_output, "%d", (p_input . decorations & ~WD_WDEF)))
                return;
        }
        else
        {
			OXTListRef t_output;
			/* UNCHECKED */ OXTListCreateMutable(',', t_output);
			
            if (p_input . decorations & WD_TITLE)
				/* UNCHECKED */ OXTListAppendCString(t_output, OXTtitlestring);
				
            if (p_input . decorations & WD_MENU)
				/* UNCHECKED */ OXTListAppendCString(t_output, OXTmenustring);
            if (p_input . decorations & WD_MINIMIZE)
				/* UNCHECKED */ OXTListAppendCString(t_output, OXTminimizestring);
				
            if (p_input . decorations & WD_MAXIMIZE)
				/* UNCHECKED */ OXTListAppendCString(t_output, OXTmaximizestring);
		
            if (p_input . decorations & WD_CLOSE)
				/* UNCHECKED */ OXTListAppendCString(t_output, OXTclosestring);
				
            if (p_input . decorations & WD_METAL)
				/* UNCHECKED */ OXTListAppendCString(t_output, OXTmetalstring);
				
            if (p_input . decorations & WD_UTILITY)
				/* UNCHECKED */ OXTListAppendCString(t_output, OXTutilitystring);
			
            if (p_input . decorations & WD_NOSHADOW)
				/* UNCHECKED */ OXTListAppendCString(t_output, OXTnoshadowstring);
				
            if (p_input . decorations & WD_FORCETASKBAR)
				/* UNCHECKED */ OXTListAppendCString(t_output, OXTforcetaskbarstring);
				
            /* UNCHECKED */ OXTListCopyAsStringAndRelease(t_output, r_output);
			return;
        }
    }
    else
    {
        if (OXTStringCreateWithCString(OXTdefaultstring, r_output))
            return;
    }
    
    ctxt . Throw();
}

static void OXTInterfaceDecorationFree(OXTExecContext& ctxt, OXTInterfaceDecoration& p_input)
{
}

static OXTExecCustomTypeInfo _kOXTInterfaceDecorationTypeInfo =
{
	"Interface.Decoration",
	sizeof(OXTInterfaceDecoration),
	(void *)OXTInterfaceDecorationParse,
	(void *)OXTInterfaceDecorationFormat,
	(void *)OXTInterfaceDecorationFree
};

////////////////////////////////////////////////////////////////////////////////

struct OXTInterfaceStackPassword
{
    OXTStringRef password;
    bool password_set;
};

static void OXTInterfaceStackPasswordParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTInterfaceStackPassword& r_output)
{

}

static void OXTInterfaceStackPasswordFormat(OXTExecContext& ctxt, const OXTInterfaceLayer& p_input, OXTStringRef& r_output)
{

}

static void OXTInterfaceStackPasswordFree(OXTExecContext& ctxt, OXTInterfaceLayer& p_input)
{
}

static OXTExecCustomTypeInfo _kOXTInterfaceStackPasswordTypeInfo =
{
	"Interface.StackPassword",
	sizeof(OXTInterfaceStackPassword),
	(void *)OXTInterfaceStackPasswordParse,
	(void *)OXTInterfaceStackPasswordFormat,
	(void *)OXTInterfaceStackPasswordFree
};

//////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceStackFullscreenModeElementInfo[] =
{
	{"", kOXTStackFullscreenResize, false},
	{"exactfit", kOXTStackFullscreenExactFit, false},
	{"letterbox", kOXTStackFullscreenLetterbox, false},
	{"noborder", kOXTStackFullscreenNoBorder, false},
	{"noscale", kOXTStackFullscreenNoScale, false},
    // AL-2014-05-27: [[ Bug 12509 ]] showAll not added to refactored fullscreen modes
    {"showAll", kOXTStackFullscreenShowAll, false},
	{"", kOXTStackFullscreenModeNone, true},
};

static OXTExecEnumTypeInfo _kOXTInterfaceStackFullscreenModeTypeInfo =
{
	"Interface.StackFullscreenMode",
	sizeof(_kOXTInterfaceStackFullscreenModeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceStackFullscreenModeElementInfo
};

////////////////////////////////////////////////////////////////////////////////

OXTExecEnumTypeInfo *kOXTInterfaceStackStyleTypeInfo = &_kOXTInterfaceStackStyleTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceCharsetTypeInfo = &_kOXTInterfaceCharsetTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceCompositorTypeTypeInfo = &_kOXTInterfaceCompositorTypeTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceStackFullscreenModeTypeInfo = &_kOXTInterfaceStackFullscreenModeTypeInfo;
OXTExecCustomTypeInfo *kOXTInterfaceDecorationTypeInfo = &_kOXTInterfaceDecorationTypeInfo;
OXTExecCustomTypeInfo *kOXTInterfaceStackPasswordTypeInfo = &_kOXTInterfaceStackPasswordTypeInfo;

////////////////////////////////////////////////////////////////////////////////

void OXTStack::GetFullscreen(OXTExecContext& ctxt, bool &r_setting)
{
	r_setting = getextendedstate(ECS_FULLSCREEN);
}

void OXTStack::SetFullscreen(OXTExecContext& ctxt, bool setting)
{
	if (getextendedstate(ECS_FULLSCREEN) != setting)
	{
        // IM-2014-01-16: [[ StackScale ]] Save the old rect here as view_setfullscreen() will update the stack rect
        if (setting)
            old_rect = rect;
        else
            rect = old_rect;
        
        // IM-2014-02-12: [[ Bug 11783 ]] We may also need to reset the fonts on Windows when
        //   fullscreen is changed
        bool t_ideal_layout;
        t_ideal_layout = getuseideallayout();
        
		setextendedstate(setting, ECS_FULLSCREEN);
        view_setfullscreen(setting);
        
        if ((t_ideal_layout != getuseideallayout()) && opened)
            purgefonts();
	}
}

void OXTStack::GetFullscreenMode(OXTExecContext& ctxt, intenum_t& r_mode)
{
    r_mode = view_getfullscreenmode();
}

void OXTStack::SetFullscreenMode(OXTExecContext& ctxt, intenum_t p_mode)
{
    // MW-2013-11-07: [[ Bug 11393 ]] Whether we need to reset fonts depends
    //   on both formatForPrinting and fullscreenmode (on Windows).
    
    bool t_ideal_layout;
    t_ideal_layout = getuseideallayout();
    
    if (p_mode != view_getfullscreenmode())
        view_setfullscreenmode((OXTStackFullscreenMode)p_mode);
    
    if ((t_ideal_layout != getuseideallayout()) && opened)
        purgefonts();
}

void OXTStack::GetScaleFactor(OXTExecContext& ctxt, double& r_scale)
{
    r_scale = view_get_content_scale();
}

void OXTStack::SetScaleFactor(OXTExecContext& ctxt, double p_scale)
{
    if (p_scale <= 0)
    {
        ctxt . LegacyThrow(EE_STACK_BADSCALEFACTOR);
        return;
    }
    
    view_set_content_scale(p_scale);
}

void OXTStack::SetName(OXTExecContext& ctxt, OXTStringRef p_name)
{
	bool t_success;
	t_success = true;

	// MW-2008-10-28: [[ ParentScripts ]] If this stack has its 'has parentscripts'
	//   flag set, temporarily store a copy of the current name.
	OXTNewAutoNameRef t_old_name;
	if (getextendedstate(ECS_HAS_PARENTSCRIPTS))
	{
        t_old_name = getname();
	}

	// We don't allow ',' in stack names - so coerce to '_'.
	OXTAutoStringRef t_new_string;
	if (t_success)
		t_success = OXTStringMutableCopy(p_name, &t_new_string);
	
	if (t_success)
		t_success = OXTStringFindAndReplaceChar(*t_new_string, ',', '_', kOXTCompareExact);

	if (t_success)
	{
		// If the name is going to be empty, coerce to 'Untitled'.
		if (OXTStringGetLength(*t_new_string) == 0)
		{
			OXTAutoStringRef t_untitled;
			t_success = OXTStringCreateWithCString(OXTuntitledstring, &t_untitled);
			if (t_success)
				OXTObject::SetName(ctxt, *t_untitled);
		}
		else
			OXTObject::SetName(ctxt, *t_new_string);
	}

	if (t_success && !ctxt . HasError())
	{
		dirtywindowname();

		// MW-2008-10-28: [[ ParentScripts ]] If there is a copy of the old name, then
		//   it means this stack potentially has parent scripts...
		if (*t_old_name != NULL)
		{
			// If the name has changed process...
			if (!hasname(*t_old_name))
			{
				// First flush any references to parentScripts on this stack
				OXTParentScript::FlushStack(this);
				setextendedstate(false, ECS_HAS_PARENTSCRIPTS);
			}
		}
	}
}

void OXTStack::SetId(OXTExecContext& ctxt, uinteger_t p_new_id)
{
	if (p_new_id < obj_id)
	{
		ctxt . LegacyThrow(EE_STACK_BADID);
		return;
	}
	if (obj_id != p_new_id)
	{
		uint4 oldid = obj_id;
		obj_id = (uint4)p_new_id;
		message_with_args(OXTM_id_changed, oldid, obj_id);
	}
}

void OXTStack::SetVisible(OXTExecContext& ctxt, uint32_t part, bool setting)
{
	bool t_was_visible;
	t_was_visible = getflag(F_VISIBLE);

	OXTObject::SetVisible(ctxt, part, setting);
	if (opened && (!(state & CS_IGNORE_CLOSE)) )
	{
		if (flags & F_VISIBLE)
		{
			dirtywindowname();

			// OXT-Beyond: While a stack is hidden, nothing marks it to be drawn. The tiles
			// that a stack with acceleratedRendering keeps are those from before it was
			// hidden, or there are none yet, and the window would show these.
			if (!t_was_visible && view_getacceleratedrendering())
				dirtyall();

			openwindow(mode >= WM_PULLDOWN);
		}
		else
		{
			OXTCardGetHost() -> ForgetCard(curcard);
			m_window->Close();
		}
		OXTscreen->sync(getw());
        
#ifdef _WINDOWS_DESKTOP
        // On Windows force a redraw, otherwise a stack with a windowshape does not show
        if (setting && (windowshapeid != 0))
            dirtyall();
#endif
	}
}

void OXTStack::GetNumber(OXTExecContext& ctxt, uinteger_t& r_number)
{
	uint2 num;

	if (parent && !OXTdispatcher -> ismainstack(this))
	{
		OXTStack *sptr;
		sptr = parent.GetAs<OXTStack>();
		sptr -> count(CT_STACK, CT_UNDEFINED, this, num);
	}
	else
		num = 0;

	r_number = num;
}

void OXTStack::GetLayer(OXTExecContext& ctxt, integer_t& r_layer)
{
	r_layer = 0;
}

void OXTStack::GetFileName(OXTExecContext& ctxt, OXTStringRef& r_file_name)
{
	r_file_name = OXTValueRetain(filename);
}

void OXTStack::SetFileName(OXTExecContext& ctxt, OXTStringRef p_file_name)
{	
	// MW-2007-03-15: [[ Bug 616 ]] Throw an error if you try and set the filename of a substack
	if (!OXTdispatcher->ismainstack(this))
	{
		ctxt . LegacyThrow(EE_STACK_NOTMAINSTACK);
		return;
	}
	
	OXTValueAssign(filename, p_file_name);
}

void OXTStack::GetEffectiveFileName(OXTExecContext& ctxt, OXTStringRef& r_file_name)
{
	if (parent && !OXTdispatcher -> ismainstack(this))
	{
		OXTStack *sptr;
		sptr = parent.GetAs<OXTStack>();
		sptr -> GetEffectiveFileName(ctxt, r_file_name);
		return;
	}

	r_file_name = OXTValueRetain(filename);
}

void OXTStack::GetSaveCompressed(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = true;
}

void OXTStack::SetSaveCompressed(OXTExecContext& ctxt, bool setting)
{
	//	NO OP
}

void OXTStack::GetCantAbort(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_CANT_ABORT);
}

void OXTStack::SetCantAbort(OXTExecContext& ctxt, bool setting)
{
	changeflag(setting, F_CANT_ABORT);
}

void OXTStack::GetCantDelete(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_S_CANT_DELETE);
}

void OXTStack::SetCantDelete(OXTExecContext& ctxt, bool setting)
{
	changeflag(setting, F_S_CANT_DELETE);
}

void OXTStack::GetStyle(OXTExecContext& ctxt, intenum_t& r_style)
{
	int style = getstyleint(flags) + WM_TOP_LEVEL_LOCKED;
	
	switch (style)
	{
	case WM_MODELESS:
	case WM_PALETTE:
	case WM_MODAL:
	case WM_SHEET:
	case WM_DRAWER:
		r_style = (intenum_t)style;
		break;
	default:
		r_style = WM_TOP_LEVEL;
		break;
	}
}

void OXTStack::SetStyle(OXTExecContext& ctxt, intenum_t p_style)
{
	flags &= ~F_STYLE;

	switch (p_style)
	{
	case WM_PALETTE:
		flags |= WM_PALETTE - WM_TOP_LEVEL_LOCKED;
		break;
	case WM_MODELESS:
		flags |= WM_MODELESS - WM_TOP_LEVEL_LOCKED;
		break;
    case WM_MODAL:
    case WM_SHEET:
        flags |= WM_MODAL - WM_TOP_LEVEL_LOCKED;
        break;
	default:
		break;
	}

	if (opened)
	{
		mode = WM_TOP_LEVEL;
		reopenwindow();
	}
}

void OXTStack::GetCantModify(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_CANT_MODIFY);
}

void OXTStack::SetCantModify(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_CANT_MODIFY) && opened)
	{
		if (!iskeyed())
		{
			flags ^= F_CANT_MODIFY;
			ctxt . LegacyThrow(EE_STACK_NOKEY);
			return;
		}
		if (mode == WM_TOP_LEVEL || mode == WM_TOP_LEVEL_LOCKED)
		{
			if (flags & F_CANT_MODIFY || !OXTdispatcher->cut(True))
				mode = WM_TOP_LEVEL_LOCKED;
			else
				mode = WM_TOP_LEVEL;
		}
		stopedit();
		dirtywindowname();
		resetcursor(True);
		OXTOpenStacksTop(this);
	}
}

void OXTStack::GetCantPeek(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = true;
}

void OXTStack::SetCantPeek(OXTExecContext& ctxt, bool setting)
{
	// NO OP
}

void OXTStack::GetDynamicPaths(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_DYNAMIC_PATHS);
}

void OXTStack::SetDynamicPaths(OXTExecContext& ctxt, bool setting)
{
	changeflag(setting, F_DYNAMIC_PATHS);
}

void OXTStack::GetDestroyStack(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_DESTROY_STACK);
}

void OXTStack::SetDestroyStack(OXTExecContext& ctxt, bool setting)
{
	changeflag(setting, F_DESTROY_STACK);
}

void OXTStack::GetDestroyWindow(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_DESTROY_WINDOW);
}

void OXTStack::SetDestroyWindow(OXTExecContext& ctxt, bool setting)
{
	changeflag(setting, F_DESTROY_WINDOW);
}

void OXTStack::GetAlwaysBuffer(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_ALWAYS_BUFFER);
}

void OXTStack::SetAlwaysBuffer(OXTExecContext& ctxt, bool setting)
{
	changeflag(setting, F_ALWAYS_BUFFER);
}

void OXTStack::GetLabel(OXTExecContext& ctxt, OXTStringRef& r_label)
{
	r_label = OXTValueRetain(title);
}

void OXTStack::SetLabel(OXTExecContext& ctxt, OXTStringRef p_label)
{
	OXTValueAssign(title, p_label);
	dirtywindowname();
}

void OXTStack::GetUnicodeLabel(OXTExecContext& ctxt, OXTDataRef& r_label)
{
	if (OXTStringEncode(title, kOXTStringEncodingUTF16, false, r_label))
		return;
		
	ctxt . Throw();
}

void OXTStack::SetUnicodeLabel(OXTExecContext& ctxt, OXTDataRef p_label)
{
	OXTAutoStringRef t_new_label;
	if (OXTStringDecode(p_label, kOXTStringEncodingUTF16, false, &t_new_label))
	{
		SetLabel(ctxt, *t_new_label);
		return;
	}

	ctxt . Throw();
}

void OXTStack::SetDecoration(Properties which, bool setting)
{
	uint4 t_old_flags = flags;
	uint2 t_old_decorations = decorations;

	if (!(flags & F_DECORATIONS))
		decorations = WD_MENU | WD_TITLE | WD_MINIMIZE | WD_MAXIMIZE | WD_CLOSE;
	flags |= F_DECORATIONS;

	uint4 bflags;

	switch (which)
	{
	case P_CLOSE_BOX:
		bflags = WD_CLOSE;
		break;
	case P_COLLAPSE_BOX:
	case P_MINIMIZE_BOX:
		bflags = WD_MINIMIZE;
		break;
	case P_ZOOM_BOX:
	case P_MAXIMIZE_BOX:
		bflags = WD_MAXIMIZE;
		break;
	case P_LIVE_RESIZING:
		bflags = WD_LIVERESIZING;
		break;
	case P_SYSTEM_WINDOW:
		bflags = WD_UTILITY;
		break;
	case P_METAL:
		bflags = WD_METAL;
		break;
	case P_SHADOW:
		setting = !setting;
		bflags = WD_NOSHADOW;
		break;
	default:
		bflags = 0;
		break;
	}
	if (setting)
		decorations |= bflags;
	else
		decorations &= ~bflags;
	
	// (An open stack gets another window also when nothing has changed, as it
	// always has)
	if (opened || flags != t_old_flags || decorations != t_old_decorations)
		remakewindow();
}

void OXTStack::GetCloseBox(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_DECORATIONS) && decorations & WD_CLOSE;
}

void OXTStack::SetCloseBox(OXTExecContext& ctxt, bool setting)
{
	SetDecoration(P_CLOSE_BOX, setting);
}

void OXTStack::GetZoomBox(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_DECORATIONS) && decorations & WD_MAXIMIZE;
}

void OXTStack::SetZoomBox(OXTExecContext& ctxt, bool setting)
{
	SetDecoration(P_ZOOM_BOX, setting);
}

void OXTStack::GetDraggable(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_DECORATIONS) && decorations & WD_TITLE;
}

void OXTStack::SetDraggable(OXTExecContext& ctxt, bool setting)
{
	SetDecoration(P_DRAGGABLE, setting);
}

void OXTStack::GetCollapseBox(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_DECORATIONS) && decorations & WD_TITLE;
}

void OXTStack::SetCollapseBox(OXTExecContext& ctxt, bool setting)
{
	SetDecoration(P_COLLAPSE_BOX, setting);
}

void OXTStack::GetLiveResizing(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_DECORATIONS) && decorations & WD_LIVERESIZING;
}

void OXTStack::SetLiveResizing(OXTExecContext& ctxt, bool setting)
{
	SetDecoration(P_LIVE_RESIZING, setting);
}

void OXTStack::GetSystemWindow(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_DECORATIONS) && decorations & WD_UTILITY;
}

void OXTStack::SetSystemWindow(OXTExecContext& ctxt, bool setting)
{
	SetDecoration(P_SYSTEM_WINDOW, setting);
}

void OXTStack::GetMetal(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_DECORATIONS) && decorations & WD_METAL;
}

void OXTStack::SetMetal(OXTExecContext& ctxt, bool setting)
{
	SetDecoration(P_METAL, setting);
}

void OXTStack::GetWindowShadow(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = (flags & F_DECORATIONS && decorations & WD_NOSHADOW) == False;
}

void OXTStack::SetWindowShadow(OXTExecContext& ctxt, bool setting)
{
	SetDecoration(P_SHADOW, setting);
}

void OXTStack::GetResizable(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_RESIZABLE);
}

void OXTStack::SetResizable(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_RESIZABLE))
		remakewindow();
}

void OXTStack::GetMinWidth(OXTExecContext& ctxt, uinteger_t& r_width)
{
	r_width = minwidth;
}

void OXTStack::SetMinWidth(OXTExecContext& ctxt, uinteger_t p_width)
{
	minwidth = p_width;
	if (minwidth > maxwidth)
		maxwidth = minwidth;
	if (opened)
	{
		m_window->UpdateStyle();
		setgeom();
	}
}

void OXTStack::GetMaxWidth(OXTExecContext& ctxt, uinteger_t& r_width)
{
	r_width = maxwidth;
}

void OXTStack::SetMaxWidth(OXTExecContext& ctxt, uinteger_t p_width)
{
	maxwidth = p_width;
	if (minwidth > maxwidth)
		minwidth = maxwidth;
	if (opened)
	{
		m_window->UpdateStyle();
		setgeom();
	}
}

void OXTStack::GetMinHeight(OXTExecContext& ctxt, uinteger_t& r_height)
{
	r_height = minheight;
}

void OXTStack::SetMinHeight(OXTExecContext& ctxt, uinteger_t p_height)
{
	minheight = p_height;
	if (minheight > maxheight)
		maxheight = minheight;
	if (opened)
	{
		m_window->UpdateStyle();
		setgeom();
	}
}

void OXTStack::GetMaxHeight(OXTExecContext& ctxt, uinteger_t& r_height)
{
	r_height = maxheight;
}

void OXTStack::SetMaxHeight(OXTExecContext& ctxt, uinteger_t p_height)
{
	maxheight = p_height;
	if (minheight > maxheight)
		minheight = maxheight;
	if (opened)
	{
		m_window->UpdateStyle();
		setgeom();
	}
}

void OXTStack::GetRecentNames(OXTExecContext& ctxt, OXTStringRef& r_names)
{
	if (OXTRecentCardsCopyList(ctxt, this, P_SHORT_NAME, r_names))
		return;

	ctxt . Throw();
}

void OXTStack::GetRecentCards(OXTExecContext& ctxt, OXTStringRef& r_cards)
{
	if (OXTRecentCardsCopyList(ctxt, this, P_LONG_ID, r_cards))
		return;

	ctxt . Throw();
}

void OXTStack::GetIconic(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getstate(CS_ICONIC) != False;
}

void OXTStack::SetIconic(OXTExecContext& ctxt, bool setting)
{
	uint4 newstate = state;
	
	// SN-2014-08-28: [[ Bug 13289 ]] Actually set the flags to the new iconic state
	if (changestate(setting, CS_ICONIC))
	{
		if (setting)
			newstate |= CS_ICONIC;
		else
			newstate &= ~CS_ICONIC;
        if (opened)
        {
            //SMR 1261 don't set state to allow iconify() to take care of housekeeping
            // need to check X11 to make sure OXTStack::iconify() (in stack2.cpp) is called when this prop is set
            m_window->UpdateStyle();
            if (newstate & CS_ICONIC)
                m_window->Iconify();
            else
                m_window->Uniconify();
        }
	}
}

void OXTStack::GetStartUpIconic(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_START_UP_ICONIC) == True;
}

void OXTStack::SetStartUpIconic(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_START_UP_ICONIC) && opened)
		m_window->UpdateStyle();
}

void OXTStack::GetIcon(OXTExecContext& ctxt, uinteger_t& r_id)
{
	r_id = iconid;
}

void OXTStack::SetIcon(OXTExecContext& ctxt, uinteger_t p_id)
{
	if (opened)
		iconid = p_id;
}

void OXTStack::GetOwner(OXTExecContext& ctxt, OXTStringRef& r_owner)
{
	if (parent && !OXTdispatcher -> ismainstack(this))
		parent -> GetLongId(ctxt, 0, r_owner);
}

void OXTStack::GetMainStack(OXTExecContext& ctxt, OXTStringRef& r_main_stack)
{
	OXTStack *sptr = this;

	if (parent && !OXTdispatcher->ismainstack(sptr))
		sptr = parent.GetAs<OXTStack>();

	r_main_stack = OXTValueRetain(OXTNameGetString(sptr->getname()));
}

void OXTStack::SetMainStack(OXTExecContext& ctxt, OXTStringRef p_main_stack)
{
	OXTStack *stackptr = nil;

	OXTNewAutoNameRef t_name;
	/* UNCHECKED */ OXTNameCreate(p_main_stack, &t_name);
	if ((stackptr = OXTdispatcher -> findstackname(*t_name)) == nil)
	{
		ctxt . LegacyThrow(EE_STACK_NOMAINSTACK);
		return;
	}

	if (stackptr != this && !OXTdispatcher -> ismainstack(stackptr))
	{
		ctxt . LegacyThrow(EE_STACK_NOTMAINSTACK);
		return;
	}
	
	if (parent && this != OXTdispatcher -> gethome() && (substacks == nil || stackptr == this))
	{
		bool t_this_is_mainstack;
		t_this_is_mainstack = OXTdispatcher -> ismainstack(this) == True;

		// OK-2008-04-10 : Added parameters to mainstackChanged message to specify the new
		// and old mainstack names.
		OXTObject *t_old_stackptr;
		if (t_this_is_mainstack)
			t_old_stackptr = this;
		else
			t_old_stackptr = parent;

		//   If this was previously a mainstack, then it will be referenced by (name, NULL).
		//   If this was previously a substack, it will have been referenced by (name, old_mainstack).

		if (t_this_is_mainstack)
			OXTdispatcher -> removestack(this);
		else
		{
			OXTStack *pstack = parent.GetAs<OXTStack>();
			remove(pstack -> substacks);
			// MW-2012-09-07: [[ Bug 10372 ]] If the stack no longer has substacks, then 
			//   make sure we undo the extraopen.
			if (pstack -> substacks == nil)
				pstack -> extraclose(true);
		}

		if (stackptr == this)
		{
			OXTdispatcher -> appendstack(this);
			parent = OXTdispatcher -> gethome();
		}
		else
		{
			// MW-2012-09-07: [[ Bug 10372 ]] If the stack doesn't have substacks, then
			//   make sure we apply the extraopen (as it's about to have some!).
			if (stackptr -> substacks == nil)
				stackptr -> extraopen(true);
			appendto(stackptr -> substacks);
			parent = stackptr;
		}

        // Any inherited properties have changed so force a redraw
        dirtyall();
        
		// OK-2008-04-10 : Added parameters to mainstackChanged message to specify the new
		// and old mainstack names.
		message_with_valueref_args(OXTM_main_stack_changed, t_old_stackptr -> getname(), stackptr -> getname());
	}
	else
	{
		ctxt . LegacyThrow(EE_STACK_CANTSETMAINSTACK);
		return;
	}
}

void OXTStack::GetSubstacks(OXTExecContext& ctxt, OXTStringRef& r_substacks)
{
	if (substacks == nil)
		return;

	bool t_success;
	t_success = true;

	OXTAutoListRef t_substacks_list;

	if (t_success)
		t_success = OXTListCreateMutable('\n', &t_substacks_list);

	OXTStack *sptr = substacks;
	do
	{
		if (t_success)
			t_success = OXTListAppend(*t_substacks_list, sptr -> getname());

		sptr = sptr -> next();
	}
	while (t_success && sptr != substacks);

	if (t_success)
		t_success = OXTListCopyAsString(*t_substacks_list, r_substacks);

	if (t_success)
		return;
	
	ctxt . Throw();
}

void OXTStack::SetSubstacks(OXTExecContext& ctxt, OXTStringRef p_substacks)
{
	if (p_substacks == nil)
		return;

	if (!OXTdispatcher->ismainstack(this))
	{
		ctxt . LegacyThrow(EE_STACK_NOTMAINSTACK);
		return;
	}
	
	bool t_success;
	t_success = true;

	// MW-2012-09-07: [[ Bug 10372 ]] Record the old stack of substackedness so we
	//   can work out later whether we need to extraopen/close.
	bool t_had_substacks;
	t_had_substacks = substacks != nil;

	OXTStack *oldsubs = substacks;
	substacks = nil;

	uindex_t t_old_offset;
	t_old_offset = 0;
	uindex_t t_new_offset;
	t_new_offset = 0;

	uindex_t t_length;
	t_length = OXTStringGetLength(p_substacks);

	while (t_success && t_old_offset <= t_length)
	{
		OXTAutoStringRef t_name_string;
		
		if (!OXTStringFirstIndexOfChar(p_substacks, '\n', t_old_offset, kOXTCompareExact, t_new_offset))
			t_new_offset = t_length;

		t_success = OXTStringCopySubstring(p_substacks, OXTRangeMakeMinMax(t_old_offset, t_new_offset), &t_name_string);
		if (t_success && t_new_offset > t_old_offset)
		{
			// If tsub is one of the existing substacks of the stack, it is set to
			// non-null, as it needs to be removed.
			OXTStack *tsub = oldsubs;
			if (tsub != nil)
			{
				// Lookup 't_name_string' as a name, if it doesn't exist it can't exist as a substack
				// name.
                OXTNameRef t_name = OXTNameLookupCaseless(*t_name_string);
                if (t_name != nullptr)
                {
					while (tsub -> hasname(t_name))
					{
						tsub = (OXTStack *)tsub->nptr;
						if (tsub == oldsubs)
						{
							tsub = nil;
							break;
						}
					}
				}
			}
			// OK-2008-04-10 : Added parameters to mainstackChanged message
			bool t_was_mainstack;
			if (tsub == nil)
			{
				OXTNewAutoNameRef t_stack_name;
				/* UNCHECKED */ OXTNameCreate(*t_name_string, &t_stack_name);
				OXTStack *toclone = OXTdispatcher -> findstackname(*t_stack_name);
				t_was_mainstack = OXTdispatcher -> ismainstack(toclone) == True;	

				if (toclone != nil)
					tsub = new (nothrow) OXTStack(*toclone);
			}
			else
			{
				// If we are here then it means tsub was found in the current list of
				// substacks of this stack.
				t_was_mainstack = false;
				tsub -> remove(oldsubs);
			}

			if (tsub != nil)
			{
				OXTObject *t_old_mainstack;
				if (t_was_mainstack)
					t_old_mainstack = tsub;
				else
					t_old_mainstack = tsub -> getparent();

				tsub -> appendto(substacks);
				tsub -> parent = this;
				tsub -> message_with_valueref_args(OXTM_main_stack_changed, t_old_mainstack -> getname(), getname());
			}
			else
				ctxt . LegacyThrow(EE_STACK_BADSUBSTACK);
		}
		t_old_offset = t_new_offset + 1;
	}
	
	if (t_success)
	{
		while (oldsubs != nil)
		{
			OXTStack *dsub = (OXTStack *)oldsubs->remove(oldsubs);
			delete dsub;
		}

		// MW-2012-09-07: [[ Bug 10372 ]] Make sure we sync the appropriate extraopen/close with
		//   the updated substackness of this stack.
		if (t_had_substacks && substacks == nil)
			extraclose(true);
		else if (!t_had_substacks && substacks != nil)
			extraopen(true);

		// MW-2011-08-17: [[ Redraw ]] This seems a little extreme, but leave as is
		//   for now.
		OXTRedrawDirtyScreen();
		return;
	}

	ctxt . Throw();
}

void OXTStack::GetGroupProps(OXTExecContext& ctxt, Properties which, OXTStringRef& r_props)
{
	OXTControl *startptr = editing == nil ? controls : savecontrols;
	OXTControl *optr = startptr;

	OXTAutoListRef t_prop_list;

	bool t_success;
	t_success = true;

	if (t_success)
		t_success = OXTListCreateMutable('\n', &t_prop_list);

	if (t_success && optr != nil)
	{
		bool t_want_background;
		t_want_background = which == P_BACKGROUND_NAMES || which == P_BACKGROUND_IDS;
		
		bool t_want_shared;
		t_want_shared = which == P_SHARED_GROUP_NAMES || which == P_SHARED_GROUP_IDS;

		do
		{
			// MW-2011-08-08: [[ Groups ]] Use 'isbackground()' rather than !F_GROUP_ONLY.
			OXTGroup *t_group;
			t_group = nil;
			if (optr->gettype() == CT_GROUP)
				t_group = static_cast<OXTGroup *>(optr);

			optr = optr -> next();

			if (t_group == nil)
				continue;

			if (t_want_background && !t_group -> isbackground())
				continue;

			if (t_want_shared && !t_group -> isshared())
				continue;

			OXTAutoStringRef t_property;

			if (which == P_BACKGROUND_NAMES || which == P_SHARED_GROUP_NAMES)
			{
				t_group -> GetShortName(ctxt, &t_property);
				t_success = !ctxt . HasError();
			}
			else
			{
				uint32_t t_id;
				t_group -> GetId(ctxt, t_id);
				t_success = OXTStringFormat(&t_property, "%d", t_id);
			}

			if (t_success)
				t_success = OXTListAppend(*t_prop_list, *t_property);
		}
		while (t_success && optr != startptr);
	}

	if (t_success)
		t_success = OXTListCopyAsString(*t_prop_list, r_props);

	if (t_success)
		return;

	ctxt . Throw();
}

void OXTStack::GetBackgroundNames(OXTExecContext& ctxt, OXTStringRef& r_names)
{
	GetGroupProps(ctxt, P_BACKGROUND_NAMES, r_names);
}

void OXTStack::GetBackgroundIds(OXTExecContext& ctxt, OXTStringRef& r_ids)
{
	GetGroupProps(ctxt, P_BACKGROUND_IDS, r_ids);
}

void OXTStack::GetSharedGroupNames(OXTExecContext& ctxt, OXTStringRef& r_names)
{
	GetGroupProps(ctxt, P_SHARED_GROUP_NAMES, r_names);
}

void OXTStack::GetSharedGroupIds(OXTExecContext& ctxt, OXTStringRef& r_ids)
{
	GetGroupProps(ctxt, P_SHARED_GROUP_IDS, r_ids);
}

void OXTStack::GetCardIds(OXTExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_ids)
{
    OXTObject::GetCardIds(ctxt, cards, true, 0, r_count, r_ids);
}

void OXTStack::GetCardNames(OXTExecContext& ctxt, uindex_t& r_count, OXTStringRef*& r_names)
{
    OXTObject::GetCardNames(ctxt, cards, true, 0, r_count, r_names);
}

void OXTStack::GetEditBackground(OXTExecContext& ctxt, bool& r_value)
{
	r_value = editing != nil;
}

void OXTStack::SetEditBackground(OXTExecContext& ctxt, bool p_value)
{
	if (opened)
	{
		if (p_value)
		{
			OXTGroup *gptr = (OXTGroup *)curcard->getchild(CT_FIRST, kOXTEmptyString, CT_GROUP, CT_UNDEFINED);
			if (gptr == nil)
				gptr = getbackground(CT_FIRST, kOXTEmptyString, CT_GROUP);
			if (gptr != nil)
				startedit(gptr);
		}
		else
			stopedit();
		dirtywindowname();
		return;
	}

	ctxt . Throw();
}

void OXTStack::GetExternals(OXTExecContext& ctxt, OXTStringRef& r_externals)
{
	if (externalfiles == nil)
		return;

	r_externals = OXTValueRetain(externalfiles);
}

void OXTStack::SetExternals(OXTExecContext& ctxt, OXTStringRef p_externals)
{
	OXTValueAssign(externalfiles, p_externals);
}

void OXTStack::GetExternalCommands(OXTExecContext& ctxt, OXTStringRef& r_commands)
{
	if (m_externals != nil)
		m_externals -> ListHandlers(HT_MESSAGE, r_commands);
}

void OXTStack::GetExternalFunctions(OXTExecContext& ctxt, OXTStringRef& r_functions)
{
	if (m_externals != nil)
		m_externals -> ListHandlers(HT_FUNCTION, r_functions);
}

void OXTStack::GetExternalPackages(OXTExecContext& ctxt, OXTStringRef& r_externals)
{
	if (m_externals != nil)
		m_externals -> ListExternals(r_externals);
}

void OXTStack::GetMode(OXTExecContext& ctxt, integer_t& r_mode)
{
	r_mode = getmode();
}

void OXTStack::GetWmPlace(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_WM_PLACE) == True;
}

void OXTStack::SetWmPlace(OXTExecContext& ctxt, bool setting)
{
	changeflag(setting, F_WM_PLACE);
}

void OXTStack::GetWindowId(OXTExecContext& ctxt, uinteger_t& r_id)
{
    r_id = OXTscreen -> dtouint((Drawable)m_window->GetHandle());
}

void OXTStack::GetPixmapId(OXTExecContext& ctxt, uinteger_t& r_id)
{
	r_id = 0;
}

void OXTStack::GetHcAddressing(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_HC_ADDRESSING) == True;
}

void OXTStack::SetHcAddressing(OXTExecContext& ctxt, bool setting)
{
	changeflag(setting, F_HC_ADDRESSING);
}

void OXTStack::GetHcStack(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_HC_STACK) == True;
}

void OXTStack::GetSize(OXTExecContext& ctxt, uinteger_t& r_size)
{
	uint4 t_size;
	/* UNCHECKED */ OXTU_stoui4(STACK_SIZE, t_size);
	r_size = t_size;
}

void OXTStack::GetFreeSize(OXTExecContext& ctxt, uinteger_t& r_size)
{
	uint4 t_size;
	/* UNCHECKED */ OXTU_stoui4(FREE_SIZE, t_size);
	r_size = t_size;
}

void OXTStack::GetLockScreen(OXTExecContext& ctxt, bool& r_locked)
{
	// MW-2011-08-18: [[ Redraw ]] Update to use redraw.
	r_locked = OXTRedrawIsScreenLocked();
}

void OXTStack::SetLockScreen(OXTExecContext& ctxt, bool lock)
{
	// MW-2011-08-18: [[ Redraw ]] Update to use redraw.
	if (lock)
		OXTRedrawLockScreen();
	else
		OXTRedrawUnlockScreenWithEffects();
}

void OXTStack::GetStackFiles(OXTExecContext& ctxt, OXTStringRef& r_files)
{
	if (getstackfiles(r_files))
		return;

	ctxt . Throw();
}

void OXTStack::SetStackFiles(OXTExecContext& ctxt, OXTStringRef p_files)
{
	while (nstackfiles--)
	{
		OXTValueRelease(stackfiles[nstackfiles].stackname);
		OXTValueRelease(stackfiles[nstackfiles].filename);
	}
	delete[] stackfiles; /* Allocated with new[] */

    if (stringtostackfiles(p_files, &stackfiles, nstackfiles))
        return;

	ctxt . Throw();
}

void OXTStack::GetMenuBar(OXTExecContext& ctxt, OXTStringRef& r_menubar)
{
	r_menubar = OXTValueRetain(OXTNameGetString(getmenubar()));
}

void OXTStack::SetMenuBar(OXTExecContext& ctxt, OXTStringRef p_menubar)
{
	bool t_success;
	t_success = true;

	OXTNewAutoNameRef t_new_menubar;

	if (t_success)
		t_success = OXTNameCreate(p_menubar, &t_new_menubar);

	if (t_success && !OXTNameIsEqualToCaseless(getmenubar(), *t_new_menubar))
	{
        OXTValueAssign(_menubar, *t_new_menubar);
        
        if (!hasmenubar())
            flags &= ~F_MENU_BAR;
        else
            flags |= F_MENU_BAR;
        
        if (opened)
        {
            setgeom();
            updatemenubar();

            // MW-2011-08-17: [[ Redraw ]] Tell the stack to dirty all of itself.
            dirtyall();
        }
	}

	if (t_success)
		return;

	ctxt . Throw();
}

void OXTStack::GetEditMenus(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getstate(CS_EDIT_MENUS) == True;
}

void OXTStack::SetEditMenus(OXTExecContext& ctxt, bool setting)
{
	if (changestate(setting, CS_EDIT_MENUS) && opened)
	{
		setgeom();
		updatemenubar();
	}
}

void OXTStack::GetVScroll(OXTExecContext& ctxt, integer_t& r_scroll)
{
	r_scroll = getscroll();
}

void OXTStack::GetCharset(OXTExecContext& ctxt, intenum_t& r_charset)
{
#ifdef _MACOSX
		r_charset = (state & CS_TRANSLATED) != 0 ? 0 : 1;
#else
		r_charset = (state & CS_TRANSLATED) != 0 ? 1 : 0;
#endif
}

void OXTStack::GetFormatForPrinting(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_FORMAT_FOR_PRINTING);
}

void OXTStack::SetFormatForPrinting(OXTExecContext& ctxt, bool setting)
{
    // MW-2013-11-07: [[ Bug 11393 ]] Whether we need to reset fonts depends
    //   on both formatForPrinting and fullscreenmode (on Windows).
    
    bool t_ideal_layout;
    t_ideal_layout = getuseideallayout();
    
	if (changeflag(setting, F_FORMAT_FOR_PRINTING) && (getuseideallayout() != t_ideal_layout) && opened)
		purgefonts();
}

// How the links of all stacks look now, for one that gets this of its own
static Linkatts *copy_link_settings(void)
{
	Linkatts *t_links;
	/* UNCHECKED */ t_links = new (nothrow) Linkatts(OXTInterfaceLinkSettings());
	if (t_links -> colorname != nil)
		OXTValueRetain(t_links -> colorname);
	if (t_links -> hilitecolorname != nil)
		OXTValueRetain(t_links -> hilitecolorname);
	if (t_links -> visitedcolorname != nil)
		OXTValueRetain(t_links -> visitedcolorname);
	return t_links;
}

void OXTStack::SetLinkAtt(OXTExecContext& ctxt, Properties which, OXTInterfaceNamedColor p_color)
{
	if (p_color . name != nil && OXTStringGetLength(p_color . name) == 0)
	{
		if (linkatts != nil)
		{
			OXTValueRelease(linkatts->colorname);
			OXTValueRelease(linkatts->hilitecolorname);
			OXTValueRelease(linkatts->visitedcolorname);
			delete linkatts;
			linkatts = nil;
		}
	}
	else
	{
		if (linkatts == nil)
			linkatts = copy_link_settings();
		switch (which)
		{
		case P_LINK_COLOR:
			set_interface_color(linkatts->color, linkatts->colorname, p_color);
			break;
		case P_LINK_HILITE_COLOR:
			set_interface_color(linkatts->hilitecolor, linkatts->hilitecolorname, p_color);
			break;
		case P_LINK_VISITED_COLOR:
			set_interface_color(linkatts->visitedcolor, linkatts->visitedcolorname, p_color);
			break;
		default:
			break;
		}
	}
	
	// MW-2011-08-17: [[ Redraw ]] Tell the stack to dirty all of itself.
	dirtyall();
}


void OXTStack::GetLinkColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	if (linkatts == nil)
		r_color . name = OXTValueRetain(kOXTEmptyString);
	else
	{
		const Linkatts *la = getlinkatts();
		get_interface_color(la->color, la->colorname, r_color);
	}
}

void OXTStack::SetLinkColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& p_color)
{
	SetLinkAtt(ctxt, P_LINK_COLOR, p_color);
}

void OXTStack::GetEffectiveLinkColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	const Linkatts *la = getlinkatts();
	get_interface_color(la->color, la->colorname, r_color);
}

void OXTStack::GetLinkHiliteColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	if (linkatts == nil)
		r_color . name = OXTValueRetain(kOXTEmptyString);
	else
	{
		const Linkatts *la = getlinkatts();
        // AL-2014-10-21: [[ Bug 13717 ]] Get the correct link attribute
		get_interface_color(la->hilitecolor, la->hilitecolorname, r_color);
	}
}

void OXTStack::SetLinkHiliteColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& p_color)
{
	SetLinkAtt(ctxt, P_LINK_HILITE_COLOR, p_color);
}

void OXTStack::GetEffectiveLinkHiliteColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	const Linkatts *la = getlinkatts();
    // AL-2014-10-21: [[ Bug 13717 ]] Get the correct link attribute
	get_interface_color(la->hilitecolor, la->hilitecolorname, r_color);
}

void OXTStack::GetLinkVisitedColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	if (linkatts == nil)
		r_color . name = OXTValueRetain(kOXTEmptyString);
	else
	{
		const Linkatts *la = getlinkatts();
        // AL-2014-10-21: [[ Bug 13717 ]] Get the correct link attribute
		get_interface_color(la->visitedcolor, la->visitedcolorname, r_color);
	}
}

void OXTStack::SetLinkVisitedColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& p_color)
{
    // AL-2014-10-21: [[ Bug 13717 ]] Set the correct link attribute
	SetLinkAtt(ctxt, P_LINK_VISITED_COLOR, p_color);
}

void OXTStack::GetEffectiveLinkVisitedColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	const Linkatts *la = getlinkatts();
    // AL-2014-10-21: [[ Bug 13717 ]] Get the correct link attribute
	get_interface_color(la->visitedcolor, la->visitedcolorname, r_color);
}

void OXTStack::GetUnderlineLinks(OXTExecContext& ctxt, bool*& r_value)
{
	if (linkatts == nil)
		r_value = nil;
	else
	{
		const Linkatts *la = getlinkatts();
		*r_value = la->underline == True;
	}
}

void OXTStack::SetUnderlineLinks(OXTExecContext& ctxt, bool* p_value)
{
    if (p_value == nil)
    {
        if (linkatts == NULL)
            return;

        OXTValueRelease(linkatts->colorname);
        OXTValueRelease(linkatts->hilitecolorname);
        OXTValueRelease(linkatts->visitedcolorname);
        delete linkatts;
        linkatts = nil;
    }
    else
    {
        if (linkatts == nil)
            linkatts = copy_link_settings();

        linkatts->underline = *p_value;
    }
	// MW-2011-08-17: [[ Redraw ]] Tell the stack to dirty all of itself.
	dirtyall();
}

void OXTStack::GetEffectiveUnderlineLinks(OXTExecContext& ctxt, bool& r_value)
{
	const Linkatts *la = getlinkatts();
	r_value = la->underline == True;
}

void OXTStack::GetWindowShape(OXTExecContext& ctxt, uinteger_t& r_shape)
{
	r_shape = windowshapeid;
}

void OXTStack::SetWindowShape(OXTExecContext& ctxt, uinteger_t p_shape)
{
	// unless we opened the window ourselves, we can't change the window shape
	windowshapeid = p_shape;
	if (windowshapeid)
	{
		// MW-2011-10-08: [[ Bug 4198 ]] Make sure we preserve the shadow status of the stack.
		decorations = WD_SHAPE | (decorations & WD_NOSHADOW);
		flags |= F_DECORATIONS;
		
#if defined(_DESKTOP)
		// MW-2004-04-27: [[Deep Masks]] If a window already has a mask, replace it now to avoid flicker
		if (m_window->GetShape() != NULL)
		{
			OXTImage *t_image;
			// MW-2009-02-02: [[ Improved image search ]] Search for the appropriate image object using the standard method.
			t_image = resolveimageid(windowshapeid);
			if (t_image != NULL)
			{
                // IM-2014-10-22: [[ Bug 13746 ]] use common loadwindowshape() method
                loadwindowshape();
                return;
			}
		}
#endif
	}
	else
	{
		decorations &= ~WD_SHAPE;
		flags &= ~F_DECORATIONS;
	}
	
	remakewindow();
	
#if defined(_DESKTOP)
	// MW-2011-08-17: [[ Redraw ]] Tell the stack to dirty all of itself.
	if (opened && m_window->GetShape() != NULL)
		dirtyall();
#endif
}

void OXTStack::SetBlendLevel(OXTExecContext& ctxt, uinteger_t p_level)
{
	// OXT-Beyond: the window's blendLevel is the opacity it was last given
	// (when it was made, by applyupdates or by a visual effect), and
	// applyupdates gives the window the stack's blendLevel when the two
	// differ. It was moved on here to the blendLevel being replaced, so a
	// second set before the window was updated lost the first: set twice in
	// one handler, or while the stack was closed in the window it keeps, the
	// window kept the opacity it had. The IDE opens the Message Box invisible
	// at a blendLevel of 99 as it starts, closes it, and sets it to 0 twice
	// before it is opened again: on a Mac its window stayed see-through and
	// the Message Box never appeared (bwmilby, openxtalk.org p=26650, once
	// the Message Box stopped making its window again at every open).
	OXTObject::SetBlendLevel(ctxt, p_level);

	// MW-2011-11-03: [[ Bug 9852 ]] Make sure an update is scheduled to sync the
	//   opacity.
	OXTRedrawScheduleUpdateForStack(this);
}

void OXTStack::GetScreen(OXTExecContext& ctxt, integer_t& r_screen)
{
	OXTDisplay t_display;
    if (OXTscreen -> getnearestdisplay(rect, t_display))
        r_screen = t_display . index + 1;
    else
        r_screen = 0;
}

void OXTStack::GetCurrentCard(OXTExecContext& ctxt, OXTStringRef& r_card)
{
	if (curcard != nil)
		curcard -> GetShortName(ctxt, r_card);
}

void OXTStack::SetCurrentCard(OXTExecContext& ctxt, OXTStringRef p_card)
{
	OXTCard *t_card;
	t_card = getchild(CT_EXPRESSION, p_card, CT_CARD);
	if (t_card != NULL)
		setcard(t_card, False, False);
}


void OXTStack::GetModifiedMark(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getextendedstate(ECS_MODIFIED_MARK);
}

void OXTStack::SetModifiedMark(OXTExecContext& ctxt, bool setting)
{
	if (changeextendedstate(setting, ECS_MODIFIED_MARK) && opened)
		m_window->UpdateModifiedMark();
}

void OXTStack::GetAcceleratedRendering(OXTExecContext& ctxt, bool& r_value)
{
	r_value = view_getacceleratedrendering();
}

void OXTStack::SetAcceleratedRendering(OXTExecContext& ctxt, bool p_value)
{
	view_setacceleratedrendering(p_value);
}

void OXTStack::GetCompositorType(OXTExecContext& ctxt, intenum_t& r_type)
{
	intenum_t t_type;
	t_type = (intenum_t)view_getcompositortype();
	r_type = t_type;
}

void OXTStack::SetCompositorType(OXTExecContext& ctxt, intenum_t p_type)
{
	OXTTileCacheCompositorType t_type;

	if (p_type == kOXTTileCacheCompositorOpenGL)
	{
		if (OXTTileCacheSupportsCompositor(kOXTTileCacheCompositorDynamicOpenGL))
			t_type = kOXTTileCacheCompositorDynamicOpenGL;
		else
			t_type = kOXTTileCacheCompositorStaticOpenGL;
	}
	else
		t_type = (OXTTileCacheCompositorType)p_type;

	if (!OXTTileCacheSupportsCompositor(t_type))
	{
		ctxt . LegacyThrow(EE_COMPOSITOR_NOTSUPPORTED);
		return;
	}

    view_setcompositortype(t_type);
    
	dirtyall();
}

void OXTStack::GetDeferScreenUpdates(OXTExecContext& ctxt, bool& r_value)
{
	r_value = m_defer_updates;
}

void OXTStack::SetDeferScreenUpdates(OXTExecContext& ctxt, bool p_value)
{
	m_defer_updates = p_value;
}

void OXTStack::GetEffectiveDeferScreenUpdates(OXTExecContext& ctxt, bool& r_value)
{
	r_value = m_defer_updates && view_getacceleratedrendering();
}

void OXTStack::SetDecorations(OXTExecContext& ctxt, const OXTInterfaceDecoration& p_value)
{
    uint2 olddec = decorations;
    uint4 oldflags = flags;
    
    if (p_value . has_decorations)
        flags |= F_DECORATIONS;
    else
        flags &= ~F_DECORATIONS;
    
    decorations = p_value . decorations;
    
    if (flags != oldflags || decorations != olddec)
        remakewindow();
}

void OXTStack::GetDecorations(OXTExecContext& ctxt, OXTInterfaceDecoration& r_value)
{
    r_value . has_decorations = (flags & F_DECORATIONS) != False;
    r_value . decorations = decorations;
}

void OXTStack::SetCompositorTileSize(OXTExecContext& ctxt, uinteger_t *p_value)
{
    if (p_value == nil)
    {
        ctxt . LegacyThrow(EE_OBJECT_NAN);
        return;
    }
    
    if (!view_isvalidcompositortilesize(*p_value))
    {
        ctxt . LegacyThrow(EE_COMPOSITOR_INVALIDTILESIZE);
        return;
    }
    
    view_setcompositortilesize(*p_value);
}

void OXTStack::GetCompositorTileSize(OXTExecContext& ctxt, uinteger_t*& r_value)
{
    if (!view_getacceleratedrendering())
        r_value = nil;
    else
    {
        uint32_t t_value;
        t_value = view_getcompositortilesize();
        *r_value = t_value;
    }
}

void OXTStack::SetCompositorCacheLimit(OXTExecContext& ctxt, uinteger_t *p_value)
{
    if (p_value == nil)
    {
        ctxt . LegacyThrow(EE_OBJECT_NAN);
        return;
    }
    
    view_setcompositorcachelimit(*p_value);
}

void OXTStack::GetCompositorCacheLimit(OXTExecContext& ctxt, uinteger_t*& r_value)
{
    if (!view_getacceleratedrendering())
        r_value = nil;
    else
    {
        uint32_t t_value;
        t_value = view_getcompositorcachelimit();
        *r_value = t_value;
    }
}

void OXTStack::SetForePixel(OXTExecContext& ctxt, uinteger_t* pixel)
{
    OXTObject::SetForePixel(ctxt, pixel);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetBackPixel(OXTExecContext& ctxt, uinteger_t* pixel)
{
    OXTObject::SetBackPixel(ctxt, pixel);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetHilitePixel(OXTExecContext& ctxt, uinteger_t* pixel)
{
    OXTObject::SetHilitePixel(ctxt, pixel);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetBorderPixel(OXTExecContext& ctxt, uinteger_t* pixel)
{
    OXTObject::SetBorderPixel(ctxt, pixel);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetTopPixel(OXTExecContext& ctxt, uinteger_t* pixel)
{
    OXTObject::SetTopPixel(ctxt, pixel);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetBottomPixel(OXTExecContext& ctxt, uinteger_t* pixel)
{
    OXTObject::SetBottomPixel(ctxt, pixel);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetShadowPixel(OXTExecContext& ctxt, uinteger_t* pixel)
{
    OXTObject::SetShadowPixel(ctxt, pixel);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetFocusPixel(OXTExecContext& ctxt, uinteger_t* pixel)
{
    OXTObject::SetFocusPixel(ctxt, pixel);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetForeColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& r_color)
{
    OXTObject::SetForeColor(ctxt, r_color);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetBackColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& r_color)
{
	OXTObject::SetBackColor(ctxt, r_color);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetHiliteColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& r_color)
{
    OXTObject::SetHiliteColor(ctxt, r_color);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetBorderColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& r_color)
{
    OXTObject::SetBorderColor(ctxt, r_color);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetTopColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& r_color)
{
    OXTObject::SetTopColor(ctxt, r_color);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetBottomColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& r_color)
{
    OXTObject::SetBottomColor(ctxt, r_color);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetShadowColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& r_color)
{
    OXTObject::SetShadowColor(ctxt, r_color);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetFocusColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& r_color)
{
    OXTObject::SetFocusColor(ctxt, r_color);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetForePattern(OXTExecContext& ctxt, uinteger_t* pixel)
{
    OXTObject::SetForePattern(ctxt, pixel);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetBackPattern(OXTExecContext& ctxt, uinteger_t* pixel)
{
    OXTObject::SetBackPattern(ctxt, pixel);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetHilitePattern(OXTExecContext& ctxt, uinteger_t* pixel)
{
    OXTObject::SetHilitePattern(ctxt, pixel);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetBorderPattern(OXTExecContext& ctxt, uinteger_t* pixel)
{
    OXTObject::SetBorderPattern(ctxt, pixel);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetTopPattern(OXTExecContext& ctxt, uinteger_t* pixel)
{
    OXTObject::SetTopPattern(ctxt, pixel);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetBottomPattern(OXTExecContext& ctxt, uinteger_t* pixel)
{
    OXTObject::SetBottomPattern(ctxt, pixel);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetShadowPattern(OXTExecContext& ctxt, uinteger_t* pixel)
{
    OXTObject::SetShadowPattern(ctxt, pixel);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetFocusPattern(OXTExecContext& ctxt, uinteger_t* pixel)
{
    OXTObject::SetFocusPattern(ctxt, pixel);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetTextHeight(OXTExecContext& ctxt, uinteger_t* height)
{
    OXTObject::SetTextHeight(ctxt, height);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetTextFont(OXTExecContext& ctxt, OXTStringRef font)
{
    OXTObject::SetTextFont(ctxt, font);
    if (!ctxt . HasError())
        OXTRedrawDirtyScreen();
}

void OXTStack::SetTextSize(OXTExecContext& ctxt, uinteger_t* size)
{
    OXTObject::SetTextSize(ctxt, size);
    OXTRedrawDirtyScreen();
}

void OXTStack::SetTextStyle(OXTExecContext& ctxt, const OXTInterfaceTextStyle& p_style)
{
    OXTObject::SetTextStyle(ctxt, p_style);
    OXTRedrawDirtyScreen();
}

void OXTStack::GetPassword(OXTExecContext& ctxt, OXTValueRef& r_value)
{
	r_value = OXTValueRetain(kOXTEmptyData);
}

void OXTStack::SetPassword(OXTExecContext &ctxt, OXTValueRef p_password)
{
    OXTeerror->add(EE_STACK_PASSWORD_NOT_SUPPORTED, 0, 0);
    ctxt . Throw();
}

void OXTStack::GetKey(OXTExecContext& ctxt, OXTValueRef& r_value)
{
    // OK-2010-02-11: [[Bug 8610]] - Passkey property more useful if it returns
    //   whether or not the script is available.
    r_value = OXTValueRetain(iskeyed() ? kOXTTrue : kOXTFalse);
}

void OXTStack::SetKey(OXTExecContext &ctxt, OXTValueRef p_password)
{
    OXTeerror->add(EE_STACK_PASSWORD_NOT_SUPPORTED, 0, 0);
    ctxt . Throw();
}

// SN-2014-06-25: [[ IgnoreMouseEvents ]] Setter and getter for the P_IGNORE_MOUSE_EVENTS property
void OXTStack::SetIgnoreMouseEvents(OXTExecContext &ctxt, bool p_ignore)
{
    // (A stack that was closed keeps its window for the next time)
    if (changeextendedstate(p_ignore, ECS_IGNORE_MOUSE_EVENTS))
        m_window->UpdateIgnoresMouse();
}

void OXTStack::GetIgnoreMouseEvents(OXTExecContext &ctxt, bool &r_ignored)
{
    r_ignored = getextendedstate(ECS_IGNORE_MOUSE_EVENTS);
}

// OXT-Beyond: the stack's hyperTalkCompatible (OXTStack::ishypertalkcompatible).
// Kept as the stack's custom property of the same name too, which the stack
// is saved with (OXTStack::loadhypertalkcompatible); set with messages locked,
// so no setProp handler can keep the two apart. A handler that is already
// compiled keeps its name check: set it before the stack's scripts compile.
void OXTStack::SetHyperTalkCompatible(OXTExecContext &ctxt, bool p_compatible)
{
    // as text, which every stack file format keeps
    OXTExecValue t_value;
    t_value . type = kOXTExecValueTypeStringRef;
    t_value . stringref_value = OXTValueRetain(p_compatible ? kOXTTrueString : kOXTFalseString);

    bool t_stored;
    {
        OXTMessagesLocked t_locked;
        t_stored = setcustomprop(ctxt, kOXTEmptyName, OXTNAME("hyperTalkCompatible"), nil, t_value);
    }
    if (!t_stored)
    {
        ctxt . Throw();
        return;
    }

    // the stack's link text, and its substacks', is drawn as HyperCard
    // drew grouped text (OXTBlock::draw)
    bool t_changed = m_hypertalk_compatible != p_compatible;
    m_hypertalk_compatible = p_compatible;
    if (t_changed)
        OXTRedrawDirtyScreen();
}

void OXTStack::GetHyperTalkCompatible(OXTExecContext &ctxt, bool &r_compatible)
{
    r_compatible = m_hypertalk_compatible;
}

// MERG-2015-08-31: [[ ScriptOnly ]] Setter and getter for scriptOnly
void OXTStack::GetScriptOnly(OXTExecContext& ctxt, bool& r_script_only)
{
    r_script_only = isscriptonly();
}

void OXTStack::SetScriptOnly(OXTExecContext& ctxt, bool p_script_only)
{
    if (haspassword())
    {
        ctxt . LegacyThrow(EE_SCRIPT_ONLY_STACK_NOPASSWORD);
        return;
    }
    
    m_is_script_only = p_script_only;
}

// MERG-2015-10-11: [[ DocumentFilename ]] Add stack documentFilename property
void OXTStack::GetDocumentFilename(OXTExecContext &ctxt, OXTStringRef& r_document_filename)
{
    r_document_filename = OXTValueRetain(m_document_filename);
}

void OXTStack::SetDocumentFilename(OXTExecContext &ctxt, OXTStringRef p_document_filename)
{
    OXTStringRef t_resolved_filename;
    
    if (OXTStringIsEmpty(p_document_filename))
    {
        t_resolved_filename = p_document_filename;
    }
    else if (!OXTS_resolvepath(p_document_filename, t_resolved_filename))
    {
        ctxt . LegacyThrow(EE_DOCUMENTFILENAME_BADFILENAME);
        return;
    }
    
    OXTValueAssign(m_document_filename, t_resolved_filename);
    
    m_window->UpdateDocumentFilename();

}

void OXTStack::SetTheme(OXTExecContext& ctxt, intenum_t p_theme)
{
    OXTObject::SetTheme(ctxt, p_theme);
    OXTRedrawDirtyScreen();
}

void OXTStack::GetShowInvisibleObjects(OXTExecContext &ctxt, bool *&r_show_invisibles)
{
	switch (gethiddenobjectvisibility())
	{
		case kOXTStackObjectVisibilityDefault:
			r_show_invisibles = nil;
			break;
			
		case kOXTStackObjectVisibilityShow:
			*r_show_invisibles = true;
			break;
			
		case kOXTStackObjectVisibilityHide:
			*r_show_invisibles = false;
			break;
	}
}

void OXTStack::SetShowInvisibleObjects(OXTExecContext &ctxt, bool *p_show_invisibles)
{
	if (p_show_invisibles == nil)
		sethiddenobjectvisibility(kOXTStackObjectVisibilityDefault);
	else if (*p_show_invisibles)
		sethiddenobjectvisibility(kOXTStackObjectVisibilityShow);
	else
		sethiddenobjectvisibility(kOXTStackObjectVisibilityHide);
}

void OXTStack::GetEffectiveShowInvisibleObjects(OXTExecContext& ctxt, bool& r_value)
{
	r_value = geteffectiveshowinvisibleobjects();
}

void OXTStack::GetMinStackFileVersion(OXTExecContext &ctxt, OXTStringRef& r_stack_file_version)
{
    uint32_t t_version = geteffectiveminimumstackfileversion();
    
    if (t_version < kOXTStackFileFormatVersion_7_0)
        t_version = kOXTStackFileFormatVersion_7_0;
    
    if (t_version % 100 == 0)
    {
        if (OXTStringFormat(r_stack_file_version, "%d.%d", t_version / 1000, (t_version % 1000) / 100))
            return;
    }
    else
    {
        if (OXTStringFormat(r_stack_file_version, "%d.%d.%d", t_version / 1000, (t_version % 1000) / 100, (t_version % 100) / 10))
            return;
    }
    
    ctxt . Throw();    
}
