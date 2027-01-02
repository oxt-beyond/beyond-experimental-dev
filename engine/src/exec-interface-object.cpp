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
   Seth Morrow (2026), Brian Milby (2026), Emily-Elizabeth Howard (2026) and
   Stam Kapetanakis (2026); its Git history and CHANGELOG.md say what
   changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"
#include "oxtio.h"
#include "sysdefs.h"

#include "globals.h"
#include "inputstate.h"
#include "messagepath.h"
#include "engine-settings.h"
#include "object.h"
#include "stack.h"
#include "objptr.h"
#include "field.h"
#include "object.h"
#include "button.h"
#include "card.h"
#include "exec.h"

#include "stack.h"
#include "card.h"
#include "dispatch.h"
#include "parentscript.h"
#include "templateobjects.h"
#include "object-host.h"
#include "hndlrlst.h"
#include "mode.h"
#include "license.h"
#include "scriptpt.h"
#include "oxterror.h"
#include "chunk.h"
#include "util.h"
#include "sellst.h"
#include "redraw.h"
#include "objectpropsets.h"
#include "nomemory.h"
#include "font.h"

#include "exec-interface.h"

#include "module-engine.h"

////////////////////////////////////////////////////////////////////////////////

OXTPropertyInfo OXTObject::kProperties[] =
{
	DEFINE_RW_OBJ_PROPERTY(P_ID, UInt32, OXTObject, Id)
	DEFINE_RW_OBJ_PROPERTY(P_SHORT_ID, UInt32, OXTObject, Id)
	DEFINE_RO_OBJ_PROPERTY(P_ABBREV_ID, String, OXTObject, AbbrevId)
	DEFINE_RO_OBJ_PART_PROPERTY(P_LONG_ID, String, OXTObject, LongId)
	DEFINE_RW_OBJ_PROPERTY(P_NAME, String, OXTObject, Name)
    // SN-2014-08-25: [[ Bug 13276 ]] Added the property definition for 'abbreviated name'
    DEFINE_RO_OBJ_PROPERTY(P_ABBREV_NAME, String, OXTObject, AbbrevName)
	DEFINE_RO_OBJ_PROPERTY(P_SHORT_NAME, String, OXTObject, ShortName)
	DEFINE_RO_OBJ_PART_PROPERTY(P_LONG_NAME, String, OXTObject, LongName)
	DEFINE_RW_OBJ_PROPERTY(P_ALT_ID, UInt32, OXTObject, AltId)
	DEFINE_RW_OBJ_PART_CUSTOM_PROPERTY(P_LAYER, InterfaceLayer, OXTObject, Layer)
	DEFINE_RW_OBJ_PROPERTY(P_SCRIPT, String, OXTObject, Script)
	DEFINE_RW_OBJ_PROPERTY(P_PARENT_SCRIPT, OptionalString, OXTObject, ParentScript)
	DEFINE_RO_OBJ_PART_PROPERTY(P_NUMBER, UInt32, OXTObject, Number)

	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_FORE_PIXEL, OptionalUInt32, OXTObject, ForePixel)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_FORE_PIXEL, UInt32, OXTObject, ForePixel)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_BACK_PIXEL, OptionalUInt32, OXTObject, BackPixel)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_BACK_PIXEL, UInt32, OXTObject, BackPixel)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_HILITE_PIXEL, OptionalUInt32, OXTObject, HilitePixel)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_HILITE_PIXEL, UInt32, OXTObject, HilitePixel)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_BORDER_PIXEL, OptionalUInt32, OXTObject, BorderPixel)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_BORDER_PIXEL, UInt32, OXTObject, BorderPixel)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_TOP_PIXEL, OptionalUInt32, OXTObject, TopPixel)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_TOP_PIXEL, UInt32, OXTObject, TopPixel)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_BOTTOM_PIXEL, OptionalUInt32, OXTObject, BottomPixel)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_BOTTOM_PIXEL, UInt32, OXTObject, BottomPixel)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_SHADOW_PIXEL, OptionalUInt32, OXTObject, ShadowPixel)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_SHADOW_PIXEL, UInt32, OXTObject, ShadowPixel)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_FOCUS_PIXEL, OptionalUInt32, OXTObject, FocusPixel)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_FOCUS_PIXEL, UInt32, OXTObject, FocusPixel)
	DEFINE_RW_OBJ_PROPERTY(P_PEN_BACK_COLOR, Any, OXTObject, PenBackColor)
	DEFINE_RW_OBJ_PROPERTY(P_BRUSH_BACK_COLOR, Any, OXTObject, PenBackColor)
	DEFINE_RW_OBJ_PROPERTY(P_PEN_PATTERN, OptionalUInt32, OXTObject, PenPattern)
	DEFINE_RW_OBJ_PROPERTY(P_BRUSH_PATTERN, OptionalUInt32, OXTObject, PenPattern)

	DEFINE_RW_OBJ_NON_EFFECTIVE_CUSTOM_PROPERTY(P_PEN_COLOR, InterfaceNamedColor, OXTObject, ForeColor)
	DEFINE_RO_OBJ_EFFECTIVE_CUSTOM_PROPERTY(P_PEN_COLOR, InterfaceNamedColor, OXTObject, ForeColor)
	DEFINE_RW_OBJ_NON_EFFECTIVE_CUSTOM_PROPERTY(P_BRUSH_COLOR, InterfaceNamedColor, OXTObject, BackColor)
	DEFINE_RO_OBJ_EFFECTIVE_CUSTOM_PROPERTY(P_BRUSH_COLOR, InterfaceNamedColor, OXTObject, BackColor)
	DEFINE_RW_OBJ_NON_EFFECTIVE_CUSTOM_PROPERTY(P_FORE_COLOR, InterfaceNamedColor, OXTObject, ForeColor)
	DEFINE_RO_OBJ_EFFECTIVE_CUSTOM_PROPERTY(P_FORE_COLOR, InterfaceNamedColor, OXTObject, ForeColor)
	DEFINE_RW_OBJ_NON_EFFECTIVE_CUSTOM_PROPERTY(P_BACK_COLOR, InterfaceNamedColor, OXTObject, BackColor)
	DEFINE_RO_OBJ_EFFECTIVE_CUSTOM_PROPERTY(P_BACK_COLOR, InterfaceNamedColor, OXTObject, BackColor)
	DEFINE_RW_OBJ_NON_EFFECTIVE_CUSTOM_PROPERTY(P_HILITE_COLOR, InterfaceNamedColor, OXTObject, HiliteColor)
	DEFINE_RO_OBJ_EFFECTIVE_CUSTOM_PROPERTY(P_HILITE_COLOR, InterfaceNamedColor, OXTObject, HiliteColor)
	DEFINE_RW_OBJ_NON_EFFECTIVE_CUSTOM_PROPERTY(P_BORDER_COLOR, InterfaceNamedColor, OXTObject, BorderColor)
	DEFINE_RO_OBJ_EFFECTIVE_CUSTOM_PROPERTY(P_BORDER_COLOR, InterfaceNamedColor, OXTObject, BorderColor)
	DEFINE_RW_OBJ_NON_EFFECTIVE_CUSTOM_PROPERTY(P_TOP_COLOR, InterfaceNamedColor, OXTObject, TopColor)
	DEFINE_RO_OBJ_EFFECTIVE_CUSTOM_PROPERTY(P_TOP_COLOR, InterfaceNamedColor, OXTObject, TopColor)
	DEFINE_RW_OBJ_NON_EFFECTIVE_CUSTOM_PROPERTY(P_BOTTOM_COLOR, InterfaceNamedColor, OXTObject, BottomColor)
	DEFINE_RO_OBJ_EFFECTIVE_CUSTOM_PROPERTY(P_BOTTOM_COLOR, InterfaceNamedColor, OXTObject, BottomColor)
	DEFINE_RW_OBJ_NON_EFFECTIVE_CUSTOM_PROPERTY(P_SHADOW_COLOR, InterfaceNamedColor, OXTObject, ShadowColor)
	DEFINE_RO_OBJ_EFFECTIVE_CUSTOM_PROPERTY(P_SHADOW_COLOR, InterfaceNamedColor, OXTObject, ShadowColor)
	DEFINE_RW_OBJ_NON_EFFECTIVE_CUSTOM_PROPERTY(P_FOCUS_COLOR, InterfaceNamedColor, OXTObject, FocusColor)
	DEFINE_RO_OBJ_EFFECTIVE_CUSTOM_PROPERTY(P_FOCUS_COLOR, InterfaceNamedColor, OXTObject, FocusColor)

	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_FORE_PATTERN, OptionalUInt32, OXTObject, ForePattern)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_FORE_PATTERN, OptionalUInt32, OXTObject, ForePattern)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_BACK_PATTERN, OptionalUInt32, OXTObject, BackPattern)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_BACK_PATTERN, OptionalUInt32, OXTObject, BackPattern)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_HILITE_PATTERN, OptionalUInt32, OXTObject, HilitePattern)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_HILITE_PATTERN, OptionalUInt32, OXTObject, HilitePattern)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_BORDER_PATTERN, OptionalUInt32, OXTObject, BorderPattern)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_BORDER_PATTERN, OptionalUInt32, OXTObject, BorderPattern)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_TOP_PATTERN, OptionalUInt32, OXTObject, TopPattern)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_TOP_PATTERN, OptionalUInt32, OXTObject, TopPattern)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_BOTTOM_PATTERN, OptionalUInt32, OXTObject, BottomPattern)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_BOTTOM_PATTERN, OptionalUInt32, OXTObject, BottomPattern)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_SHADOW_PATTERN, OptionalUInt32, OXTObject, ShadowPattern)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_SHADOW_PATTERN, OptionalUInt32, OXTObject, ShadowPattern)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_FOCUS_PATTERN, OptionalUInt32, OXTObject, FocusPattern)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_FOCUS_PATTERN, OptionalUInt32, OXTObject, FocusPattern)

	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_COLORS, String, OXTObject, Colors)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_COLORS, String, OXTObject, Colors)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_PATTERNS, String, OXTObject, Patterns)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_PATTERNS, String, OXTObject, Patterns)

	DEFINE_RW_OBJ_PROPERTY(P_LOCK_LOCATION, Bool, OXTObject, LockLocation)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_TEXT_HEIGHT, OptionalUInt16, OXTObject, TextHeight)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_TEXT_HEIGHT, UInt16, OXTObject, TextHeight)
	DEFINE_RW_OBJ_NON_EFFECTIVE_OPTIONAL_ENUM_PROPERTY(P_TEXT_ALIGN, InterfaceTextAlign, OXTObject, TextAlign)
	DEFINE_RO_OBJ_EFFECTIVE_ENUM_PROPERTY(P_TEXT_ALIGN, InterfaceTextAlign, OXTObject, TextAlign)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_TEXT_FONT, OptionalString, OXTObject, TextFont)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_TEXT_FONT, String, OXTObject, TextFont)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_TEXT_SIZE, OptionalUInt16, OXTObject, TextSize)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_TEXT_SIZE, UInt16, OXTObject, TextSize)
	DEFINE_RW_OBJ_NON_EFFECTIVE_CUSTOM_PROPERTY(P_TEXT_STYLE, InterfaceTextStyle, OXTObject, TextStyle)
	DEFINE_RO_OBJ_EFFECTIVE_CUSTOM_PROPERTY(P_TEXT_STYLE, InterfaceTextStyle, OXTObject, TextStyle)

	DEFINE_RW_OBJ_PROPERTY(P_SHOW_BORDER, Bool, OXTObject, ShowBorder)
	DEFINE_RW_OBJ_PROPERTY(P_SHOW_FOCUS_BORDER, Bool, OXTObject, ShowFocusBorder)
	DEFINE_RW_OBJ_PROPERTY(P_BORDER_WIDTH, UInt16, OXTObject, BorderWidth)
	DEFINE_RW_OBJ_PROPERTY(P_LINE_SIZE, UInt16, OXTObject, BorderWidth)
	DEFINE_RW_OBJ_PROPERTY(P_PEN_WIDTH, UInt16, OXTObject, BorderWidth)
	DEFINE_RW_OBJ_PROPERTY(P_PEN_HEIGHT, UInt16, OXTObject, BorderWidth)
	DEFINE_RW_OBJ_PROPERTY(P_OPAQUE, Bool, OXTObject, Opaque)	
	DEFINE_RW_OBJ_PROPERTY(P_FILLED, Bool, OXTObject, Opaque)
	DEFINE_RW_OBJ_CUSTOM_PROPERTY(P_SHADOW, InterfaceShadow, OXTObject, Shadow)
	DEFINE_RW_OBJ_PROPERTY(P_SHADOW_OFFSET, Int16, OXTObject, ShadowOffset)
	DEFINE_RW_OBJ_PROPERTY(P_3D, Bool, OXTObject, 3D)

    // MERG-2013-05-01: [[ EffVisible ]] Add 'effective' adjective to
    //   the visible property.
	DEFINE_RW_OBJ_PART_NON_EFFECTIVE_PROPERTY(P_VISIBLE, Bool, OXTObject, Visible)
    DEFINE_RO_OBJ_PART_EFFECTIVE_PROPERTY(P_VISIBLE, Bool, OXTObject, Visible)
	DEFINE_RW_OBJ_PART_NON_EFFECTIVE_PROPERTY(P_INVISIBLE, Bool, OXTObject, Invisible)
    DEFINE_RO_OBJ_PART_EFFECTIVE_PROPERTY(P_INVISIBLE, Bool, OXTObject, Invisible)
	DEFINE_RW_OBJ_PART_PROPERTY(P_ENABLED, Bool, OXTObject, Enabled)
	DEFINE_RW_OBJ_PART_PROPERTY(P_DISABLED, Bool, OXTObject, Disabled)
	DEFINE_RW_OBJ_PROPERTY(P_SELECTED, Bool, OXTObject, Selected)
	DEFINE_RW_OBJ_PROPERTY(P_TRAVERSAL_ON, Bool, OXTObject, TraversalOn)

	DEFINE_RO_OBJ_PROPERTY(P_OWNER, OptionalString, OXTObject, Owner)
	DEFINE_RO_OBJ_PROPERTY(P_SHORT_OWNER, OptionalString, OXTObject, ShortOwner)
	DEFINE_RO_OBJ_PROPERTY(P_ABBREV_OWNER, OptionalString, OXTObject, AbbrevOwner)
	DEFINE_RO_OBJ_PART_PROPERTY(P_LONG_OWNER, OptionalString, OXTObject, LongOwner)

	DEFINE_RW_OBJ_PART_NON_EFFECTIVE_PROPERTY(P_PROPERTIES, Array, OXTObject, Properties)
    // MERG-2013-05-07: [[ RevisedPropsProp ]] Add support for 'the effective
    //   properties of object ...'.
	DEFINE_RO_OBJ_PART_EFFECTIVE_PROPERTY(P_PROPERTIES, Array, OXTObject, Properties)
	DEFINE_RW_OBJ_PROPERTY(P_CUSTOM_PROPERTY_SET, String, OXTObject, CustomPropertySet)
	DEFINE_RW_OBJ_LIST_PROPERTY(P_CUSTOM_PROPERTY_SETS, LinesOfString, OXTObject, CustomPropertySets)

	DEFINE_RW_OBJ_ENUM_PROPERTY(P_INK, InterfaceInkNames, OXTObject, Ink)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_CANT_SELECT, Bool, OXTObject, CantSelect)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_CANT_SELECT, Bool, OXTObject, CantSelect)
	DEFINE_RW_OBJ_PROPERTY(P_BLEND_LEVEL, UInt16, OXTObject, BlendLevel)

	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_LOCATION, Point, OXTObject, Location)
	DEFINE_RW_OBJ_EFFECTIVE_PROPERTY(P_LOCATION, Point, OXTObject, Location)

	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_RECTANGLE, Rectangle, OXTObject, Rectangle)
	DEFINE_RW_OBJ_EFFECTIVE_PROPERTY(P_RECTANGLE, Rectangle, OXTObject, Rectangle)

	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_WIDTH, UInt16, OXTObject, Width)
	DEFINE_RW_OBJ_EFFECTIVE_PROPERTY(P_WIDTH, UInt16, OXTObject, Width)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_HEIGHT, UInt16, OXTObject, Height)
	DEFINE_RW_OBJ_EFFECTIVE_PROPERTY(P_HEIGHT, UInt16, OXTObject, Height)

	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_LEFT, Int16, OXTObject, Left)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_RIGHT, Int16, OXTObject, Right)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_BOTTOM, Int16, OXTObject, Bottom)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_TOP, Int16, OXTObject, Top)

	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_TOP_LEFT, Point, OXTObject, TopLeft)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_TOP_RIGHT, Point, OXTObject, TopRight)	
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_BOTTOM_LEFT, Point, OXTObject, BottomLeft)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_BOTTOM_RIGHT, Point, OXTObject, BottomRight)

	DEFINE_RW_OBJ_EFFECTIVE_PROPERTY(P_LEFT, Int16, OXTObject, Left)
	DEFINE_RW_OBJ_EFFECTIVE_PROPERTY(P_RIGHT, Int16, OXTObject, Right)
	DEFINE_RW_OBJ_EFFECTIVE_PROPERTY(P_BOTTOM, Int16, OXTObject, Bottom)
	DEFINE_RW_OBJ_EFFECTIVE_PROPERTY(P_TOP, Int16, OXTObject, Top)

	DEFINE_RW_OBJ_EFFECTIVE_PROPERTY(P_TOP_LEFT, Point, OXTObject, TopLeft)
	DEFINE_RW_OBJ_EFFECTIVE_PROPERTY(P_TOP_RIGHT, Point, OXTObject, TopRight)	
	DEFINE_RW_OBJ_EFFECTIVE_PROPERTY(P_BOTTOM_LEFT, Point, OXTObject, BottomLeft)
	DEFINE_RW_OBJ_EFFECTIVE_PROPERTY(P_BOTTOM_RIGHT, Point, OXTObject, BottomRight)

	DEFINE_RO_OBJ_ENUM_PROPERTY(P_ENCODING, InterfaceEncoding, OXTObject, Encoding)

    DEFINE_RW_OBJ_ARRAY_PROPERTY(P_TEXT_STYLE, Bool, OXTObject, TextStyleElement)
    DEFINE_RW_OBJ_ARRAY_PROPERTY(P_CUSTOM_KEYS, String, OXTObject, CustomKeysElement)
    DEFINE_RW_OBJ_ARRAY_PROPERTY(P_CUSTOM_PROPERTIES, Any, OXTObject, CustomPropertiesElement)
    DEFINE_RW_OBJ_PROPERTY(P_CUSTOM_PROPERTIES, Any, OXTObject, CustomProperties)

    DEFINE_RW_OBJ_PROPERTY(P_CUSTOM_KEYS, String, OXTObject, CustomKeys)
    
    DEFINE_RW_OBJ_NON_EFFECTIVE_ENUM_PROPERTY(P_THEME, InterfaceTheme, OXTObject, Theme)
    DEFINE_RO_OBJ_EFFECTIVE_ENUM_PROPERTY(P_THEME, InterfaceTheme, OXTObject, Theme)
    
    DEFINE_RW_OBJ_NON_EFFECTIVE_ENUM_PROPERTY(P_THEME_CONTROL_TYPE, InterfaceThemeControlType, OXTObject, ThemeControlType)
    DEFINE_RO_OBJ_EFFECTIVE_ENUM_PROPERTY(P_THEME_CONTROL_TYPE, InterfaceThemeControlType, OXTObject, ThemeControlType)

    DEFINE_RO_OBJ_ENUM_PROPERTY(P_SCRIPT_STATUS, InterfaceScriptStatus, OXTObject, ScriptStatus)
    
	DEFINE_RO_OBJ_NON_EFFECTIVE_LIST_PROPERTY(P_REV_AVAILABLE_HANDLERS, LinesOfString, OXTObject, RevAvailableHandlers)
	DEFINE_RO_OBJ_EFFECTIVE_LIST_PROPERTY(P_REV_AVAILABLE_HANDLERS, LinesOfString, OXTObject, RevAvailableHandlers)
    DEFINE_RO_OBJ_ARRAY_PROPERTY(P_REV_AVAILABLE_VARIABLES, String, OXTObject, RevAvailableVariables)
    DEFINE_RO_OBJ_PROPERTY(P_REV_AVAILABLE_VARIABLES, String, OXTObject, RevAvailableVariablesNonArray)
    
    DEFINE_RO_OBJ_NON_EFFECTIVE_PROPERTY(P_REV_SCRIPT_DESCRIPTION, Any, OXTObject, RevScriptDescription)
    DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_REV_SCRIPT_DESCRIPTION, Any, OXTObject, RevScriptDescription)

    DEFINE_RO_OBJ_PROPERTY(P_REV_BEHAVIOR_USES, Array, OXTObject, RevBehaviorUses)

};

OXTObjectPropertyTable OXTObject::kPropertyTable =
{
	nil,
	sizeof(kProperties) / sizeof(kProperties[0]),
	&kProperties[0],
	nil,
};

////////////////////////////////////////////////////////////////////////////////

typedef struct _PropList
{
	const char *token;
	uint2 value;
}
PropList;

static const PropList stackprops[] =
    {
        {"altId", P_ALT_ID},
        {"alwaysBuffer", P_ALWAYS_BUFFER},
        {"backColor", P_BACK_COLOR},
        {"backPattern", P_BACK_PATTERN},
        {"behavior", P_PARENT_SCRIPT},
        {"blendLevel", P_BLEND_LEVEL},
        {"borderColor", P_BORDER_COLOR},
        {"borderPattern", P_BORDER_PATTERN},
        {"bottomColor", P_BOTTOM_COLOR},
        {"bottomPattern", P_BOTTOM_PATTERN},
        {"cantAbort", P_CANT_ABORT},
        {"cantDelete", P_CANT_DELETE},
        {"cantModify", P_CANT_MODIFY},
        {"decorations", P_DECORATIONS},
        {"destroyStack", P_DESTROY_STACK},
        {"destroyWindow", P_DESTROY_WINDOW},
        {"dynamicPaths", P_DYNAMIC_PATHS},
        {"editMenus", P_EDIT_MENUS},
        {"externals", P_EXTERNALS},
        {"fileName", P_FILE_NAME},
        {"focusColor", P_FOCUS_COLOR},
        {"focusPattern", P_FOCUS_PATTERN},
        {"foreColor", P_FORE_COLOR},
        {"forePattern", P_FORE_PATTERN},
        {"formatForPrinting", P_FORMAT_FOR_PRINTING},
        {"fullscreen", P_FULLSCREEN},
        {"fullscreenmode", P_FULLSCREENMODE},
        {"hcAddressing", P_HC_ADDRESSING},
        {"hiliteColor", P_HILITE_COLOR},
        {"hilitePattern", P_HILITE_PATTERN},
        {"icon", P_ICON},
        {"iconic", P_ICONIC},
        {"id", P_ID},
        {"linkColor", P_LINK_COLOR},
        {"linkHiliteColor", P_LINK_HILITE_COLOR},
        {"linkVisitedColor", P_LINK_VISITED_COLOR},
        {"liveResizing", P_LIVE_RESIZING},
        {"maxHeight", P_MAX_HEIGHT},
        {"maxWidth", P_MAX_WIDTH},
        {"menubar", P_MENU_BAR},
        {"metal", P_METAL},
        {"minHeight", P_MIN_HEIGHT},
        {"minWidth", P_MIN_WIDTH},
        {"name", P_SHORT_NAME},
        {"rect", P_RECTANGLE},
        {"resizable", P_RESIZABLE},
        {"scalefactor", P_SCALE_FACTOR},
        {"shadow", P_SHADOW},
        {"shadowColor", P_SHADOW_COLOR},
        {"shadowPattern", P_SHADOW_PATTERN},
        {"shadowOffset", P_SHADOW_OFFSET},
		{"showInvisibles", P_SHOW_INVISIBLES},
        {"startUpIconic", P_START_UP_ICONIC},
        {"style", P_STYLE},
        {"stackFiles", P_STACK_FILES},
        {"systemWindow", P_SYSTEM_WINDOW},
        {"textFont", P_TEXT_FONT},
        {"textSize", P_TEXT_SIZE},
        {"textStyle", P_TEXT_STYLE},
        {"title", P_LABEL},
        {"topColor", P_TOP_COLOR},
        {"topPattern", P_TOP_PATTERN},
        {"underlineLinks", P_UNDERLINE_LINKS},
        {"visible", P_VISIBLE},
        {"windowManagerPlace", P_WM_PLACE},
        {"windowShape", P_WINDOW_SHAPE}
    };

static const PropList cardprops[] =
    {
        {"altId", P_ALT_ID},
        {"backColor", P_BACK_COLOR},
        {"backPattern", P_BACK_PATTERN},
        {"behavior", P_PARENT_SCRIPT},
        {"borderColor", P_BORDER_COLOR},
        {"borderPattern", P_BORDER_PATTERN},
        {"borderWidth", P_BORDER_WIDTH},
        {"bottomColor", P_BOTTOM_COLOR},
        {"bottomPattern", P_BOTTOM_PATTERN},
        {"blendLevel", P_BLEND_LEVEL},
        {"cantDelete", P_CANT_DELETE},
        {"defaultButton", P_DEFAULT_BUTTON},
        {"dontSearch", P_DONT_SEARCH},
        {"focusColor", P_FOCUS_COLOR},
        {"focusPattern", P_FOCUS_PATTERN},
        {"foreColor", P_FORE_COLOR},
        {"forePattern", P_FORE_PATTERN},
        {"hiliteColor", P_HILITE_COLOR},
        {"hilitePattern", P_HILITE_PATTERN},
        {"id", P_ID},
        {"ink", P_INK},
        {"layer", P_LAYER},
        {"mark", P_MARKED},
        {"name", P_SHORT_NAME},
        {"shadowColor", P_SHADOW_COLOR},
        {"shadowPattern", P_SHADOW_PATTERN},
        {"shadowOffset", P_SHADOW_OFFSET},
        {"showBorder", P_SHOW_BORDER},
        {"textFont", P_TEXT_FONT},
        {"textSize", P_TEXT_SIZE},
        {"textStyle", P_TEXT_STYLE},
        {"threeD", P_3D},
        {"topColor", P_TOP_COLOR},
        {"topPattern", P_TOP_PATTERN}
    };

static const PropList groupprops[] =
    {
        {"altId", P_ALT_ID},
        {"backColor", P_BACK_COLOR},
        {"backPattern", P_BACK_PATTERN},
        {"backgroundBehavior", P_BACKGROUND_BEHAVIOR},
        {"behavior", P_PARENT_SCRIPT},
        {"blendLevel", P_BLEND_LEVEL},
        {"borderColor", P_BORDER_COLOR},
        {"borderPattern", P_BORDER_PATTERN},
        {"borderWidth", P_BORDER_WIDTH},
        {"bottomColor", P_BOTTOM_COLOR},
        {"bottomPattern", P_BOTTOM_PATTERN},
        {"boundingRect", P_BOUNDING_RECT},
        {"cantDelete", P_CANT_DELETE},
        {"cantSelect", P_CANT_SELECT},
        {"clipsToRect", P_CLIPS_TO_RECT},
        {"colorOverlay", P_BITMAP_EFFECT_COLOR_OVERLAY},
        {"disabled", P_DISABLED},
        {"dontSearch", P_DONT_SEARCH},
        {"dropShadow", P_BITMAP_EFFECT_DROP_SHADOW},
        {"focusColor", P_FOCUS_COLOR},
        {"focusPattern", P_FOCUS_PATTERN},
        {"foreColor", P_FORE_COLOR},
        {"forePattern", P_FORE_PATTERN},
        {"hiliteColor", P_HILITE_COLOR},
        {"hilitedButton", P_HILITED_BUTTON},
        {"hilitePattern", P_HILITE_PATTERN},
        {"hScroll", P_HSCROLL},
        {"hScrollbar", P_HSCROLLBAR},
        {"id", P_ID},
        {"ink", P_INK},
        {"innerGlow", P_BITMAP_EFFECT_INNER_GLOW},
        {"innerShadow", P_BITMAP_EFFECT_INNER_SHADOW},
        {"layer", P_LAYER},
        {"layerMode", P_LAYER_MODE},
        {"lockLoc", P_LOCK_LOCATION},
        {"margins", P_MARGINS},
        {"name", P_SHORT_NAME},
        {"outerGlow", P_BITMAP_EFFECT_OUTER_GLOW},
        {"opaque", P_OPAQUE},
        {"radioBehavior", P_RADIO_BEHAVIOR},
        {"rect", P_RECTANGLE},
        // MERG-2013-06-24: [[ RevisedPropsProp ]] Include 'selectGroupedControls' in the group prop-list.
        {"selectGroupedControls", P_SELECT_GROUPED_CONTROLS},
        {"scrollbarWidth", P_SCROLLBAR_WIDTH},
        {"shadowColor", P_SHADOW_COLOR},
        {"shadowPattern", P_SHADOW_PATTERN},
        {"shadowOffset", P_SHADOW_OFFSET},
        {"sharedBehavior", P_SHARED_BEHAVIOR},
        {"showBorder", P_SHOW_BORDER},
        {"showFocusBorder", P_SHOW_FOCUS_BORDER},
        {"showName", P_SHOW_NAME},
        {"tabGroupBehavior", P_TAB_GROUP_BEHAVIOR},
        {"textFont", P_TEXT_FONT},
        {"textSize", P_TEXT_SIZE},
        {"textStyle", P_TEXT_STYLE},
        {"threeD", P_3D},
        {"topColor", P_TOP_COLOR},
        {"topPattern", P_TOP_PATTERN},
        {"traversalOn", P_TRAVERSAL_ON},
        {"unboundedHScroll", P_UNBOUNDED_HSCROLL},
        {"unboundedVScroll", P_UNBOUNDED_VSCROLL},
        {"label", P_LABEL},
        {"toolTip", P_TOOL_TIP},
        {"visible", P_VISIBLE},
        {"vScroll", P_VSCROLL},
        {"vScrollbar", P_VSCROLLBAR}
    };

static const PropList buttonprops[] =
    {
        {"accelKey", P_ACCELERATOR_KEY},
        {"accelMods", P_ACCELERATOR_MODIFIERS},
        {"accelText", P_ACCELERATOR_TEXT},
        {"altId", P_ALT_ID},
        {"armed", P_ARM},
        {"armedIcon", P_ARMED_ICON},
        {"armBorder", P_ARM_BORDER},
        {"armFill", P_ARM_FILL},
        {"autoArm", P_AUTO_ARM},
        {"autoHilite", P_AUTO_HILITE},
        {"backColor", P_BACK_COLOR},
        {"backPattern", P_BACK_PATTERN},
        {"behavior", P_PARENT_SCRIPT},
        {"blendLevel", P_BLEND_LEVEL},
        {"borderColor", P_BORDER_COLOR},
        {"borderPattern", P_BORDER_PATTERN},
        {"borderWidth", P_BORDER_WIDTH},
        {"bottomColor", P_BOTTOM_COLOR},
        {"bottomPattern", P_BOTTOM_PATTERN},
        {"cantSelect", P_CANT_SELECT},
        {"colorOverlay", P_BITMAP_EFFECT_COLOR_OVERLAY},
        {"default", P_DEFAULT},
        {"disabled", P_DISABLED},
        {"disabledIcon", P_DISABLED_ICON},
        {"dropShadow", P_BITMAP_EFFECT_DROP_SHADOW},
        {"family", P_FAMILY},
        {"focusColor", P_FOCUS_COLOR},
        {"focusPattern", P_FOCUS_PATTERN},
        {"foreColor", P_FORE_COLOR},
        {"forePattern", P_FORE_PATTERN},
        {"hilited", P_HILITE},
        {"hiliteBorder", P_HILITE_BORDER},
        {"hiliteColor", P_HILITE_COLOR},
        {"hiliteFill", P_HILITE_FILL},
        {"hiliteIcon", P_HILITED_ICON},
        {"hilitePattern", P_HILITE_PATTERN},
        {"hoverIcon", P_HOVER_ICON},
        {"icon", P_ICON},
        // AL-2014-07-23: [[ Bug 12894 ]] Add iconGravity to image properties list
        {"iconGravity", P_ICON_GRAVITY},
        {"id", P_ID},
        {"ink", P_INK},
        {"innerGlow", P_BITMAP_EFFECT_INNER_GLOW},
        {"innerShadow", P_BITMAP_EFFECT_INNER_SHADOW},
        {"label", P_LABEL},
        {"labelWidth", P_LABEL_WIDTH},
        {"layer", P_LAYER},
        {"layerMode", P_LAYER_MODE},
        {"lockLoc", P_LOCK_LOCATION},
        {"margins", P_MARGINS},
        {"menuHistory", P_MENU_HISTORY},
        {"menuLines", P_MENU_LINES},
        {"menuMouseButton", P_MENU_BUTTON},
        {"menuMode", P_MENU_MODE},
        {"menuName", P_MENU_NAME},
        {"mnemonic", P_MNEMONIC},
        {"name", P_SHORT_NAME},
        {"outerGlow", P_BITMAP_EFFECT_OUTER_GLOW},
        {"opaque", P_OPAQUE},
        {"rect", P_RECTANGLE},
        {"shadow", P_SHADOW},
        {"shadowColor", P_SHADOW_COLOR},
        {"shadowOffset", P_SHADOW_OFFSET},
        {"shadowPattern", P_SHADOW_PATTERN},
        {"sharedHilite", P_SHARED_HILITE},
        {"showBorder", P_SHOW_BORDER},
        {"showFocusBorder", P_SHOW_FOCUS_BORDER},
        {"showHilite", P_SHOW_HILITE},
        {"showIcon", P_SHOW_ICON},
        {"showName", P_SHOW_NAME},
        {"style", P_STYLE},
        {"textAlign", P_TEXT_ALIGN},
        {"textFont", P_TEXT_FONT},
        {"textSize", P_TEXT_SIZE},
        {"textStyle", P_TEXT_STYLE},
        {"threeD", P_3D},
        {"titleWidth", P_LABEL_WIDTH},
        {"topColor", P_TOP_COLOR},
        {"topPattern", P_TOP_PATTERN},
        {"traversalOn", P_TRAVERSAL_ON},
        {"text", P_TEXT},
        {"toolTip", P_TOOL_TIP},
        {"visible", P_VISIBLE},
        {"visitedIcon", P_VISITED_ICON}
    };

static const PropList fieldprops[] =
    {
        {"altId", P_ALT_ID},
        {"autoHilite", P_AUTO_HILITE},
        {"autoTab", P_AUTO_TAB},
        {"backColor", P_BACK_COLOR},
        {"backPattern", P_BACK_PATTERN},
        {"behavior", P_PARENT_SCRIPT},
        {"blendLevel", P_BLEND_LEVEL},
        {"borderColor", P_BORDER_COLOR},
        {"borderPattern", P_BORDER_PATTERN},
        {"borderWidth", P_BORDER_WIDTH},
        {"bottomColor", P_BOTTOM_COLOR},
        {"bottomPattern", P_BOTTOM_PATTERN},
        {"cantSelect", P_CANT_SELECT},
        {"colorOverlay", P_BITMAP_EFFECT_COLOR_OVERLAY},
        {"cursorMovement", P_CURSORMOVEMENT},
        {"disabled", P_DISABLED},
        {"dontSearch", P_DONT_SEARCH},
        {"dontWrap", P_DONT_WRAP},
        {"dropShadow", P_BITMAP_EFFECT_DROP_SHADOW},
        {"firstIndent", P_FIRST_INDENT},
        {"fixedLineHeight", P_FIXED_HEIGHT},
        {"focusColor", P_FOCUS_COLOR},
        {"focusPattern", P_FOCUS_PATTERN},
        {"foreColor", P_FORE_COLOR},
        {"forePattern", P_FORE_PATTERN},
        {"hGrid", P_HGRID},
        {"hiliteColor", P_HILITE_COLOR},
        {"hilitedLines", P_HILITED_LINES},
        {"hilitePattern", P_HILITE_PATTERN},
        {"hScroll", P_HSCROLL},
        {"hScrollbar", P_HSCROLLBAR},
        {"htmlText", P_HTML_TEXT},
        {"id", P_ID},
        {"ink", P_INK},
        {"innerGlow", P_BITMAP_EFFECT_INNER_GLOW},
        {"innerShadow", P_BITMAP_EFFECT_INNER_SHADOW},
        {"layer", P_LAYER},
        {"layerMode", P_LAYER_MODE},
        {"listBehavior", P_LIST_BEHAVIOR},
        {"lockLoc", P_LOCK_LOCATION},
        {"lockText", P_LOCK_TEXT},
        {"margins", P_MARGINS},
        {"multipleHilites", P_MULTIPLE_HILITES},
        {"name", P_SHORT_NAME},
        {"noncontiguousHilites", P_NONCONTIGUOUS_HILITES},
        {"outerGlow", P_BITMAP_EFFECT_OUTER_GLOW},
        {"opaque", P_OPAQUE},
        {"rect", P_RECTANGLE},
        {"scrollbarWidth", P_SCROLLBAR_WIDTH},
        {"shadow", P_SHADOW},
        {"shadowColor", P_SHADOW_COLOR},
        {"shadowOffset", P_SHADOW_OFFSET},
        {"shadowPattern", P_SHADOW_PATTERN},
        {"sharedText", P_SHARED_TEXT},
        {"showBorder", P_SHOW_BORDER},
        {"showFocusBorder", P_SHOW_FOCUS_BORDER},
        {"showLines", P_SHOW_LINES},
        {"style", P_STYLE},
        {"tabStops", P_TAB_STOPS},
        {"textAlign", P_TEXT_ALIGN},
        {"textDirection", P_TEXTDIRECTION},
        {"textFont", P_TEXT_FONT},
        {"textHeight", P_TEXT_HEIGHT},
        {"textSize", P_TEXT_SIZE},
        {"textStyle", P_TEXT_STYLE},
        {"threeD", P_3D},
        {"threeDHilite", P_3D_HILITE},
        {"toggleHilites", P_TOGGLE_HILITE},
        {"topColor", P_TOP_COLOR},
        {"topPattern", P_TOP_PATTERN},
        {"toolTip", P_TOOL_TIP},
        {"traversalOn", P_TRAVERSAL_ON},
        {"vGrid", P_VGRID},
        {"visible", P_VISIBLE},
        {"vScroll", P_VSCROLL},
        {"vScrollbar", P_VSCROLLBAR}
    };

static const PropList imageprops[] =
    {
        {"altId", P_ALT_ID},
        {"angle", P_ANGLE},
        {"alwaysBuffer", P_ALWAYS_BUFFER},
        {"backColor", P_BACK_COLOR},
        {"backPattern", P_BACK_PATTERN},
        {"behavior", P_PARENT_SCRIPT},
        {"blendLevel", P_BLEND_LEVEL},
        {"borderColor", P_BORDER_COLOR},
        {"borderPattern", P_BORDER_PATTERN},
        {"borderWidth", P_BORDER_WIDTH},
        {"bottomColor", P_BOTTOM_COLOR},
        {"bottomPattern", P_BOTTOM_PATTERN},
        {"cantSelect", P_CANT_SELECT},
        // AL-2014-07-23: [[ Bug 12894 ]] Add centerRect to image properties list
        {"centerRect", P_CENTER_RECTANGLE},
        {"colorOverlay", P_BITMAP_EFFECT_COLOR_OVERLAY},
        {"constantMask", P_CONSTANT_MASK},
        {"currentFrame", P_CURRENT_FRAME},
        {"disabled", P_DISABLED},
        {"dontDither", P_DONT_DITHER},
        {"dropShadow", P_BITMAP_EFFECT_DROP_SHADOW},
        {"fileName", P_FILE_NAME},
        {"focusColor", P_FOCUS_COLOR},
        {"focusPattern", P_FOCUS_PATTERN},
        {"foreColor", P_FORE_COLOR},
        {"forePattern", P_FORE_PATTERN},
        {"hiliteColor", P_HILITE_COLOR},
        {"hilitePattern", P_HILITE_PATTERN},
        {"hotSpot", P_HOT_SPOT},
        {"id", P_ID},
        {"ink", P_INK},
        {"innerGlow", P_BITMAP_EFFECT_INNER_GLOW},
        {"innerShadow", P_BITMAP_EFFECT_INNER_SHADOW},
        {"layer", P_LAYER},
        {"layerMode", P_LAYER_MODE},
        {"lockLoc", P_LOCK_LOCATION},
        {"name", P_SHORT_NAME},
        {"outerGlow", P_BITMAP_EFFECT_OUTER_GLOW},
        {"opaque", P_OPAQUE},
        {"palindromeFrames", P_PALINDROME_FRAMES},
        {"rect", P_RECTANGLE},
        {"repeatCount", P_REPEAT_COUNT},
        {"resizeQuality", P_RESIZE_QUALITY},
        {"shadowColor", P_SHADOW_COLOR},
        {"shadowPattern", P_SHADOW_PATTERN},
        {"shadowOffset", P_SHADOW_OFFSET},
        {"showBorder", P_SHOW_BORDER},
        {"showFocusBorder", P_SHOW_FOCUS_BORDER},
        {"text", P_TEXT},
        {"threeD", P_3D},
        {"topColor", P_TOP_COLOR},
        {"topPattern", P_TOP_PATTERN},
        {"traversalOn", P_TRAVERSAL_ON},
        {"toolTip", P_TOOL_TIP},
        {"visible", P_VISIBLE},
        {"xHot", P_XHOT},
        {"yHot", P_YHOT}
    };

static const PropList graphicprops[] =
    {
        {"altId", P_ALT_ID},
        {"angle", P_ANGLE},
        {"antialiased", P_ANTI_ALIASED},
        {"arcAngle", P_ARC_ANGLE},
        {"arrowSize", P_ARROW_SIZE},
        {"backColor", P_BACK_COLOR},
        {"backPattern", P_BACK_PATTERN},
        {"behavior", P_PARENT_SCRIPT},
        {"blendLevel", P_BLEND_LEVEL},
        {"borderColor", P_BORDER_COLOR},
        {"borderPattern", P_BORDER_PATTERN},
        {"borderWidth", P_BORDER_WIDTH},
        {"bottomColor", P_BOTTOM_COLOR},
        {"bottomPattern", P_BOTTOM_PATTERN},
        {"cantSelect", P_CANT_SELECT},
        {"colorOverlay", P_BITMAP_EFFECT_COLOR_OVERLAY},
        {"dashes", P_DASHES},
        {"disabled", P_DISABLED},
        {"dontResize", P_DONT_RESIZE},
        {"dropShadow", P_BITMAP_EFFECT_DROP_SHADOW},
        {"endArrow", P_END_ARROW},
        {"filled", P_FILLED},
        {"focusColor", P_FOCUS_COLOR},
        {"focusPattern", P_FOCUS_PATTERN},
        {"foreColor", P_FORE_COLOR},
        {"forePattern", P_FORE_PATTERN},
        {"hiliteColor", P_HILITE_COLOR},
        {"hilitePattern", P_HILITE_PATTERN},
        {"id", P_ID},
        {"ink", P_INK},
        {"innerGlow", P_BITMAP_EFFECT_INNER_GLOW},
        {"innerShadow", P_BITMAP_EFFECT_INNER_SHADOW},
        {"label", P_LABEL},
        {"layer", P_LAYER},
        {"layerMode", P_LAYER_MODE},
        {"lineSize", P_LINE_SIZE},
        {"lockLoc", P_LOCK_LOCATION},
        {"margins", P_MARGINS},
        {"markerDrawn", P_MARKER_DRAWN},
        {"markerFilled", P_MARKER_OPAQUE},
        {"markerPoints", P_MARKER_POINTS},
        {"name", P_SHORT_NAME},
        {"points", P_POINTS},
        {"polySides", P_POLY_SIDES},
        {"outerGlow", P_BITMAP_EFFECT_OUTER_GLOW},
        {"opaque", P_OPAQUE},
        {"rect", P_RECTANGLE},
        {"roundEnds", P_ROUND_ENDS},
        {"roundRadius", P_ROUND_RADIUS},
        {"shadowColor", P_SHADOW_COLOR},
        {"shadowPattern", P_SHADOW_PATTERN},
        {"shadowOffset", P_SHADOW_OFFSET},
        {"showBorder", P_SHOW_BORDER},
        {"showFocusBorder", P_SHOW_FOCUS_BORDER},
        {"showName", P_SHOW_NAME},
        {"startArrow", P_START_ARROW},
        {"style", P_STYLE},
        {"textFont", P_TEXT_FONT},
        {"textSize", P_TEXT_SIZE},
        {"textStyle", P_TEXT_STYLE},
        {"threeD", P_3D},
        {"topColor", P_TOP_COLOR},
        {"topPattern", P_TOP_PATTERN},
        {"traversalOn", P_TRAVERSAL_ON},
        {"toolTip", P_TOOL_TIP},
        {"visible", P_VISIBLE},
        {"markerLineSize", P_MARKER_LSIZE},
        {"startAngle", P_START_ANGLE},
        {"fillRule", P_FILL_RULE}, // PROPERTY - FILL RULE
        {"fillGradient", P_GRADIENT_FILL},
        {"strokeGradient", P_GRADIENT_STROKE},
        {"editMode", P_EDIT_MODE},
        {"capStyle", P_CAP_STYLE},
        {"joinStyle", P_JOIN_STYLE},
        {"miterLimit", P_MITER_LIMIT},
    };

static const PropList scrollbarprops[] =
    {
        {"altId", P_ALT_ID},
        {"backColor", P_BACK_COLOR},
        {"backPattern", P_BACK_PATTERN},
        {"behavior", P_PARENT_SCRIPT},
        {"blendLevel", P_BLEND_LEVEL},
        {"borderColor", P_BORDER_COLOR},
        {"borderPattern", P_BORDER_PATTERN},
        {"borderWidth", P_BORDER_WIDTH},
        {"bottomColor", P_BOTTOM_COLOR},
        {"bottomPattern", P_BOTTOM_PATTERN},
        {"cantSelect", P_CANT_SELECT},
        {"colorOverlay", P_BITMAP_EFFECT_COLOR_OVERLAY},
        {"disabled", P_DISABLED},
        {"dropShadow", P_BITMAP_EFFECT_DROP_SHADOW},
        {"endValue", P_END_VALUE},
        {"focusColor", P_FOCUS_COLOR},
        {"focusPattern", P_FOCUS_PATTERN},
        {"foreColor", P_FORE_COLOR},
        {"forePattern", P_FORE_PATTERN},
        {"hiliteColor", P_HILITE_COLOR},
        {"hilitePattern", P_HILITE_PATTERN},
        {"id", P_ID},
        {"ink", P_INK},
        {"innerGlow", P_BITMAP_EFFECT_INNER_GLOW},
        {"innerShadow", P_BITMAP_EFFECT_INNER_SHADOW},
        {"layer", P_LAYER},
        {"layerMode", P_LAYER_MODE},
        {"lineInc", P_LINE_INC},
        {"lockLoc", P_LOCK_LOCATION},
        {"name", P_SHORT_NAME},
        {"numberFormat", P_NUMBER_FORMAT},
        {"outerGlow", P_BITMAP_EFFECT_OUTER_GLOW},
        {"opaque", P_OPAQUE},
        {"pageInc", P_PAGE_INC},
        {"rect", P_RECTANGLE},
        {"shadowColor", P_SHADOW_COLOR},
        {"shadowPattern", P_SHADOW_PATTERN},
        {"shadowOffset", P_SHADOW_OFFSET},
        {"showBorder", P_SHOW_BORDER},
        {"showFocusBorder", P_SHOW_FOCUS_BORDER},
        {"showValue", P_SHOW_VALUE},
        {"startValue", P_START_VALUE},
        {"style", P_STYLE},
        {"textFont", P_TEXT_FONT},
        {"textSize", P_TEXT_SIZE},
        {"textStyle", P_TEXT_STYLE},
        {"threeD", P_3D},
        {"thumbPosition", P_THUMB_POS},
        {"toolTip", P_TOOL_TIP},
        {"topColor", P_TOP_COLOR},
        {"topPattern", P_TOP_PATTERN},
        {"traversalOn", P_TRAVERSAL_ON},
        {"visible", P_VISIBLE},
        {"thumbSize", P_THUMB_SIZE}
    };

static const PropList playerprops[] =
    {
        {"altId", P_ALT_ID},
        {"alwaysBuffer", P_ALWAYS_BUFFER},
        {"backColor", P_BACK_COLOR},
        {"backPattern", P_BACK_PATTERN},
        {"behavior", P_PARENT_SCRIPT},
        {"blendLevel", P_BLEND_LEVEL},
        {"borderColor", P_BORDER_COLOR},
        {"borderPattern", P_BORDER_PATTERN},
        {"borderWidth", P_BORDER_WIDTH},
        {"bottomColor", P_BOTTOM_COLOR},
        {"bottomPattern", P_BOTTOM_PATTERN},
        {"callbacks", P_CALLBACKS},
        {"cantSelect", P_CANT_SELECT},
        {"colorOverlay", P_BITMAP_EFFECT_COLOR_OVERLAY},
        {"disabled", P_DISABLED},
        {"dropShadow", P_BITMAP_EFFECT_DROP_SHADOW},
        {"endTime", P_END_TIME},
        {"fileName", P_FILE_NAME},
        {"focusColor", P_FOCUS_COLOR},
        {"focusPattern", P_FOCUS_PATTERN},
        {"foreColor", P_FORE_COLOR},
        {"forePattern", P_FORE_PATTERN},
        {"hiliteColor", P_HILITE_COLOR},
        {"hilitePattern", P_HILITE_PATTERN},
        {"id", P_ID},
        {"ink", P_INK},
        {"innerGlow", P_BITMAP_EFFECT_INNER_GLOW},
        {"innerShadow", P_BITMAP_EFFECT_INNER_SHADOW},
        {"layer", P_LAYER},
        {"layerMode", P_LAYER_MODE},
        {"lockLoc", P_LOCK_LOCATION},
        {"looping", P_LOOPING},
        {"name", P_SHORT_NAME},
        {"outerGlow", P_BITMAP_EFFECT_OUTER_GLOW},
        {"opaque", P_OPAQUE},
        {"playRate", P_PLAY_RATE},
        {"playSelection", P_PLAY_SELECTION},
        {"rect", P_RECTANGLE},
        //{"selectedareacolor", P_SELECTED_AREA_COLOR},
        {"shadowColor", P_SHADOW_COLOR},
        {"shadowPattern", P_SHADOW_PATTERN},
        {"shadowOffset", P_SHADOW_OFFSET},
        {"showBadge", P_SHOW_BADGE},
        {"showBorder", P_SHOW_BORDER},
        {"showController", P_SHOW_CONTROLLER},
        {"showFocusBorder", P_SHOW_FOCUS_BORDER},
        {"showSelection", P_SHOW_SELECTION},
        {"startTime", P_START_TIME},
        {"textFont", P_TEXT_FONT},
        {"textSize", P_TEXT_SIZE},
        {"textStyle", P_TEXT_STYLE},
        {"threeD", P_3D},
        {"toolTip", P_TOOL_TIP},
        {"topColor", P_TOP_COLOR},
        {"topPattern", P_TOP_PATTERN},
        {"traversalOn", P_TRAVERSAL_ON},
        {"visible", P_VISIBLE},
    };

static const PropList epsprops[] =
    {
        {"altId", P_ALT_ID},
        {"backColor", P_BACK_COLOR},
        {"backPattern", P_BACK_PATTERN},
        {"behavior", P_PARENT_SCRIPT},
        {"blendLevel", P_BLEND_LEVEL},
        {"borderColor", P_BORDER_COLOR},
        {"borderPattern", P_BORDER_PATTERN},
        {"borderWidth", P_BORDER_WIDTH},
        {"bottomColor", P_BOTTOM_COLOR},
        {"bottomPattern", P_BOTTOM_PATTERN},
        {"boundingBox", P_BOUNDING_RECT},
        {"cantSelect", P_CANT_SELECT},
        {"currentPage", P_CURRENT_PAGE},
        {"disabled", P_DISABLED},
        {"focusColor", P_FOCUS_COLOR},
        {"focusPattern", P_FOCUS_PATTERN},
        {"foreColor", P_FORE_COLOR},
        {"forePattern", P_FORE_PATTERN},
        {"hiliteColor", P_HILITE_COLOR},
        {"hilitePattern", P_HILITE_PATTERN},
        {"id", P_ID},
        {"ink", P_INK},
        {"layer", P_LAYER},
        {"lockLoc", P_LOCK_LOCATION},
        {"name", P_SHORT_NAME},
        {"opaque", P_OPAQUE},
        {"pageCount", P_PAGE_COUNT},
        {"postScript", P_POSTSCRIPT},
        {"prolog", P_PROLOG},
        {"rect", P_RECTANGLE},
        {"retainImage", P_RETAIN_IMAGE},
        {"retainPostScript", P_RETAIN_POSTSCRIPT},
        {"scale", P_SCALE},
        {"scaleIndependently", P_SCALE_INDEPENDENTLY},
        {"shadowColor", P_SHADOW_COLOR},
        {"shadowPattern", P_SHADOW_PATTERN},
        {"showBorder", P_SHOW_BORDER},
        {"showFocusBorder", P_SHOW_FOCUS_BORDER},
        {"threeD", P_3D},
        {"toolTip", P_TOOL_TIP},
        {"topColor", P_TOP_COLOR},
        {"topPattern", P_TOP_PATTERN},
        {"traversalOn", P_TRAVERSAL_ON},
        {"visible", P_VISIBLE},
        {"xExtent", P_X_EXTENT},
        {"xOffset", P_X_OFFSET},
        {"xScale", P_X_SCALE},
        {"yExtent", P_Y_EXTENT},
        {"yOffset", P_Y_OFFSET},
        {"xScale", P_X_SCALE},
        {"yScale", P_Y_SCALE}
    };

static const PropList colorpaletteprops[] =
    {
        {"name", P_SHORT_NAME},
        {"id", P_ID},
        {"selectedColor", P_SELECTED_COLOR},
        {"rect", P_RECTANGLE}
    };

static const PropList audioclipprops[] =
    {
        {"altID", P_ALT_ID},
        {"id", P_ID},
        {"name", P_NAME},
        {"playLoudness", P_PLAY_LOUDNESS},
    };

static const PropList videoclipprops[] =
    {
        {"altID", P_ALT_ID},
        {"dontRefresh", P_DONT_REFRESH},
        {"frameRate", P_FRAME_RATE},
        {"id", P_ID},
        {"name", P_NAME},
        {"playLoudness", P_PLAY_LOUDNESS},
        {"scale", P_SCALE},
    };

static const PropList widgetprops[] =
    {
        {"altId", P_ALT_ID},
        {"behavior", P_PARENT_SCRIPT},
        {"blendLevel", P_BLEND_LEVEL},
        // OXT-Beyond: the graphic effects, which a widget draws now (from
        // HyperXTalk #604; see is_engine_effect_prop in widget.cpp)
        {"colorOverlay", P_BITMAP_EFFECT_COLOR_OVERLAY},
        {"disabled", P_DISABLED},
        {"dropShadow", P_BITMAP_EFFECT_DROP_SHADOW},
        {"id", P_ID},
        {"ink", P_INK},
        {"innerGlow", P_BITMAP_EFFECT_INNER_GLOW},
        {"innerShadow", P_BITMAP_EFFECT_INNER_SHADOW},
        {"label", P_LABEL},
        {"layer", P_LAYER},
        {"layerMode", P_LAYER_MODE},
        {"lockLoc", P_LOCK_LOCATION},
        {"name", P_SHORT_NAME},
        {"outerGlow", P_BITMAP_EFFECT_OUTER_GLOW},
        {"rect", P_RECTANGLE},
        {"visible", P_VISIBLE},
    };

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceLayerParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTInterfaceLayer& r_output)
{
	uint4 layer;
	if (OXTStringIsEqualToCString(p_input, OXTtopstring, kOXTCompareCaseless))
		r_output . layer = MAXINT2;
	else if (OXTStringIsEqualToCString(p_input, OXTbottomstring, kOXTCompareCaseless))
		r_output . layer = 1;
	else if (OXTU_stoui4(p_input, layer))
		r_output . layer = layer;
	else
		ctxt . LegacyThrow(EE_OBJECT_LAYERNAN);
}

void OXTInterfaceLayerFormat(OXTExecContext& ctxt, const OXTInterfaceLayer& p_input, OXTStringRef& r_output)
{
	if (OXTStringFormat(r_output, "%d", p_input . layer))
		return;

	ctxt . Throw();
}

void OXTInterfaceLayerFree(OXTExecContext& ctxt, OXTInterfaceLayer& p_input)
{
}

static OXTExecCustomTypeInfo _kOXTInterfaceLayerTypeInfo =
{
	"Interface.Layer",
	sizeof(OXTInterfaceLayer),
	(void *)OXTInterfaceLayerParse,
	(void *)OXTInterfaceLayerFormat,
	(void *)OXTInterfaceLayerFree
};

//////////

static void OXTInterfaceTextStyleParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTInterfaceTextStyle& r_output)
{
	uindex_t t_length;
	t_length = OXTStringGetLength(p_input);

	if (t_length == 0)
	{
		r_output . style = 0;
		return;
	}

	uint2 style;
	style = FA_DEFAULT_STYLE;

	bool t_success;
	t_success = true;

	uindex_t t_old_offset;
	t_old_offset = 0;
	uindex_t t_new_offset;
	t_new_offset = 0;

	// OXT-Beyond: in a stack whose hyperTalkCompatible is true, HyperCard's
	//   style names (below), and the spaces after a style ("bold ,italic")
	//   and an empty style ("bold,") left out, as hcTextStyle leaves them
	bool t_hypertalk;
	t_hypertalk = ctxt . IsHyperTalkCompatible();

	while (t_success && t_old_offset <= t_length)
	{
		OXTAutoStringRef t_text_style;
		
		if (!OXTStringFirstIndexOfChar(p_input, ',', t_old_offset, kOXTCompareExact, t_new_offset))
			t_new_offset = t_length;

		while (OXTStringGetNativeCharAtIndex(p_input, t_old_offset) == ' ')
			t_old_offset++;

		uindex_t t_end_offset;
		t_end_offset = t_new_offset;
		if (t_hypertalk)
		{
			while (t_end_offset > t_old_offset && OXTStringGetNativeCharAtIndex(p_input, t_end_offset - 1) == ' ')
				t_end_offset--;
			if (t_end_offset <= t_old_offset)
			{
				t_old_offset = t_new_offset + 1;
				continue;
			}
		}

		t_success = OXTStringCopySubstring(p_input, OXTRangeMakeMinMax(t_old_offset, t_end_offset), &t_text_style);

		if (t_success)
		{
			t_old_offset = t_new_offset + 1;

			if (OXTF_setweightstring(style, *t_text_style))
				continue;
			if (OXTF_setexpandstring(style, *t_text_style))
				continue;
			if (OXTStringIsEqualToCString(*t_text_style, "oblique", kOXTCompareCaseless))
			{
				style |= FA_OBLIQUE;
				continue;
			}
			if (OXTStringIsEqualToCString(*t_text_style, "italic", kOXTCompareCaseless))
			{
				style |= FA_ITALIC;
				continue;
			}
			if (OXTStringIsEqualToCString(*t_text_style, OXTplainstring, kOXTCompareCaseless))
			{
				style = FA_DEFAULT_STYLE;
				continue;
			}
			if (OXTStringIsEqualToCString(*t_text_style, OXTmixedstring, kOXTCompareCaseless))
			{
				style = FA_DEFAULT_STYLE;
				continue;
			}
			if (OXTStringIsEqualToCString(*t_text_style, OXTboxstring, kOXTCompareCaseless))
			{
				style &= ~FA_3D_BOX;
				style |= FA_BOX;
				continue;
			}
			if (OXTStringIsEqualToCString(*t_text_style, OXTthreedboxstring, kOXTCompareCaseless))
			{
				style &= ~FA_BOX;
				style |= FA_3D_BOX;
				continue;
			}
			if (OXTStringIsEqualToCString(*t_text_style, OXTunderlinestring, kOXTCompareCaseless))
			{
				style |= FA_UNDERLINE;
				continue;
			}
			if (OXTStringIsEqualToCString(*t_text_style, OXTstrikeoutstring, kOXTCompareCaseless))
			{
				style |= FA_STRIKEOUT;
				continue;
			}
			if (OXTStringIsEqualToCString(*t_text_style, OXTgroupstring, kOXTCompareCaseless) ||
				OXTStringIsEqualToCString(*t_text_style, OXTlinkstring, kOXTCompareCaseless))
			{
				style |= FA_LINK;
				continue;
			}

			// OXT-Beyond: in a stack whose hyperTalkCompatible is true,
			//   HyperCard's own style names: condense and extend are
			//   condensed and expanded, and outline and shadow, which this
			//   engine does not draw, are left out, as the HyperCard
			//   Library's hcTextStyle does with a style written in a script
			//   (rule T32). A style that comes from a variable or a field
			//   ("bold,outline") is set without them, where it stopped the
			//   script.
			if (t_hypertalk)
			{
				if (OXTStringIsEqualToCString(*t_text_style, "condense", kOXTCompareCaseless))
				{
					style &= ~FA_EXPAND;
					style |= FA_CONDENSED;
					continue;
				}
				if (OXTStringIsEqualToCString(*t_text_style, "extend", kOXTCompareCaseless))
				{
					style &= ~FA_EXPAND;
					style |= FA_EXPANDED;
					continue;
				}
				if (OXTStringIsEqualToCString(*t_text_style, "outline", kOXTCompareCaseless) ||
					OXTStringIsEqualToCString(*t_text_style, "shadow", kOXTCompareCaseless))
					continue;
			}

			ctxt . LegacyThrow(EE_OBJECT_BADSTYLE);
			return;
		}
	}

	r_output . style = style;
}

static void OXTInterfaceTextStyleFormat(OXTExecContext& ctxt, const OXTInterfaceTextStyle& p_input, OXTStringRef& r_output)
{
	if (p_input . style == FA_DEFAULT_STYLE)
	{
		if (!OXTStringCreateWithCString(OXTplainstring, r_output))
			ctxt . Throw();
		return;
	}

    if (p_input . style == 0)
    {
        r_output = OXTValueRetain(kOXTEmptyString);
        return;
    }
    
	bool t_success;
	t_success = true;

	OXTAutoListRef t_styles;

	if (t_success)
		t_success = OXTListCreateMutable(',', &t_styles);

	if (t_success && OXTF_getweightint(p_input . style) != OXTFW_MEDIUM)
	{
		OXTAutoStringRef t_style;
		t_success = (OXTStringCreateWithCString(OXTF_getweightstring(p_input . style), &t_style) &&
						OXTListAppend(*t_styles, *t_style));
	}

	if (t_success && (p_input . style & FA_ITALIC || p_input . style & FA_OBLIQUE))
	{
		OXTAutoStringRef t_style;
		t_success = (OXTStringCreateWithCString(OXTF_getslantlongstring(p_input . style), &t_style) &&
						OXTListAppend(*t_styles, *t_style));
	}

	if (t_success && p_input . style & FA_BOX)
	{
		OXTAutoStringRef t_style;
		t_success = (OXTStringCreateWithCString(OXTboxstring, &t_style) &&
						OXTListAppend(*t_styles, *t_style));
	}

	if (t_success && p_input . style & FA_3D_BOX)
	{
		OXTAutoStringRef t_style;
		t_success = (OXTStringCreateWithCString(OXTthreedboxstring, &t_style) &&
						OXTListAppend(*t_styles, *t_style));
	}

	if (t_success && p_input . style & FA_UNDERLINE)
	{
		OXTAutoStringRef t_style;
		t_success = (OXTStringCreateWithCString(OXTunderlinestring, &t_style) &&
						OXTListAppend(*t_styles, *t_style));
	}

	if (t_success && p_input . style & FA_STRIKEOUT)
	{
		OXTAutoStringRef t_style;
		t_success = (OXTStringCreateWithCString(OXTstrikeoutstring, &t_style) &&
						OXTListAppend(*t_styles, *t_style));
	}

	// OXT-Beyond: in a stack whose hyperTalkCompatible is true, the link
	//   style is HyperCard's group, by HyperCard's name, which its scripts
	//   look for in a clicked link ("if the textStyle of the clickChunk
	//   contains "group""). The import makes HyperCard's grouped text link
	//   text, and a style with group in it sets link in every stack.
	if (t_success && p_input . style & FA_LINK)
	{
		OXTAutoStringRef t_style;
		t_success = (OXTStringCreateWithCString(ctxt . IsHyperTalkCompatible() ? OXTgroupstring : OXTlinkstring, &t_style) &&
						OXTListAppend(*t_styles, *t_style));
	}

	if (t_success && OXTF_getexpandint(p_input . style) != FE_NORMAL)
	{
		OXTAutoStringRef t_style;
		t_success = (OXTStringCreateWithCString(OXTF_getexpandstring(p_input . style), &t_style) &&
						OXTListAppend(*t_styles, *t_style));
	}	

	if (t_success)
		t_success = OXTListCopyAsString(*t_styles, r_output);

	if (t_success)
		return;

	ctxt . Throw();
}

static void OXTInterfaceTextStyleFree(OXTExecContext& ctxt, OXTInterfaceTextStyle& p_input)
{
}

static OXTExecCustomTypeInfo _kOXTInterfaceTextStyleTypeInfo =
{
	"Interface.TextStyle",
	sizeof(OXTInterfaceTextStyle),
	(void *)OXTInterfaceTextStyleParse,
	(void *)OXTInterfaceTextStyleFormat,
	(void *)OXTInterfaceTextStyleFree
};

//////////

struct OXTInterfaceShadow
{
	bool is_flag;

	union
	{
		bool flag;
		int2 shadow;
	};
};

static void OXTInterfaceShadowParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTInterfaceShadow& r_output)
{
	if (OXTTypeConvertStringToBool(p_input, r_output . flag))
		r_output . is_flag = true;
	else if (OXTU_stoi2(p_input, r_output . shadow))
		r_output . is_flag = false;
	else
		ctxt . LegacyThrow(EE_OBJECT_NAB);
}

static void OXTInterfaceShadowFormat(OXTExecContext& ctxt, const OXTInterfaceShadow& p_input, OXTStringRef& r_output)
{
    if (p_input . is_flag)
    {
        if (p_input . flag)
            r_output = OXTValueRetain(kOXTTrueString);
        else
            r_output = OXTValueRetain(kOXTFalseString);
    }
    else
        OXTMust(ctxt . FormatInteger(p_input . shadow, r_output));
}

static void OXTInterfaceShadowFree(OXTExecContext& ctxt, OXTInterfaceShadow& p_input)
{
}

static OXTExecCustomTypeInfo _kOXTInterfaceShadowTypeInfo =
{
	"Interface.Shadow",
	sizeof(OXTInterfaceShadow),
	(void *)OXTInterfaceShadowParse,
	(void *)OXTInterfaceShadowFormat,
	(void *)OXTInterfaceShadowFree
};

//////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceTextAlignElementInfo[] =
{	
	{ OXTleftstring, F_ALIGN_LEFT, false },
	{ "", F_ALIGN_LEFT, false },
	{ OXTcenterstring, F_ALIGN_CENTER, false },
	{ OXTrightstring, F_ALIGN_RIGHT, false },
	{ OXTjustifystring, F_ALIGN_JUSTIFY, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceTextAlignTypeInfo =
{
	"Interface.TextAlign",
	sizeof(_kOXTInterfaceTextAlignElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceTextAlignElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceInkNamesElementInfo[] =
{	
	{ "clear", GXclear, false },
	{ "srcAnd", GXand, false },
	{ "srcAndReverse", GXandReverse, false },
	{ "srcCopy", GXcopy, false },
	{ "notSrcAnd", GXandInverted, false },
	{ "noop", GXnoop, false },
	{ "srcXor", GXxor, false },
	{ "srcOr", GXor, false },
	{ "notSrcAndReverse", GXnor, false },
	{ "notSrcXor", GXequiv, false },
	{ "reverse", GXinvert, false },
	{ "srcOrReverse", GXorReverse, false },
	{ "notSrcCopy", GXcopyInverted, false },
	{ "notSrcOr", GXorInverted, false },
	{ "notSrcOrReverse", GXnand, false },
	{ "set", GXset, false },
	{ "srcBic", GXsrcBic, false },
	{ "notSrcBic", GXnotSrcBic, false },
	{ "blend", GXblend, false },
	{ "addpin", GXaddpin, false },
	{ "addOver", GXaddOver, false },
	{ "subPin", GXsubPin, false },
	{ "transparent", GXtransparent, false },
	{ "addMax", GXaddMax, false },
	{ "subOver", GXsubOver, false },
	{ "adMin", GXaddMin, false },
	{ "blendClear", GXblendClear, false },
	{ "blendSrc", GXblendSrc, false },
	{ "blendDst", GXblendDst, false },
	{ "blendSrcOver", GXblendSrcOver, false },
	{ "blendDstOver", GXblendDstOver, false },
	{ "blendSrcIn", GXblendSrcIn, false },
	{ "blendDstIn", GXblendDstIn, false },
	{ "blendSrcOut", GXblendSrcOut, false },
	{ "blendDstOut", GXblendDstOut, false },
	{ "blendSrcAtop", GXblendSrcAtop, false },
	{ "blendDstAtop", GXblendDstAtop, false },
	{ "blendXor", GXblendXor, false },
	{ "blendPlus", GXblendPlus, false },
	{ "blendMultiply", GXblendMultiply, false },
	{ "blendScreen", GXblendScreen, false },
	{ "blendOverlay", GXblendOverlay, false },
	{ "blendDarken", GXblendDarken, false },
	{ "blendLighten", GXblendLighten, false },
	{ "blendDodge", GXblendDodge, false },
	{ "blendBurn", GXblendBurn, false },
	{ "blendHardLight", GXblendHardLight, false },
	{ "blendSoftLight", GXblendSoftLight, false },
	{ "blendDifference", GXblendDifference, false },
	{ "blendExclusion", GXblendExclusion, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceInkNamesTypeInfo =
{
	"Interface.InkNames",
	sizeof(_kOXTInterfaceInkNamesElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceInkNamesElementInfo
};

//////////

void OXTInterfaceTriStateParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTInterfaceTriState& r_output)
{
    if (OXTStringIsEqualToCString(p_input, "mixed", kOXTCompareCaseless))
    {
        r_output . value = kOXTTristateMixed;
        return;
    }

    bool t_bool = false;
    if (OXTTypeConvertStringToBool(p_input, t_bool))
    {
        r_output . value = t_bool;
        return;
    }
    
    ctxt . LegacyThrow(EE_OBJECT_NAB);
}

void OXTInterfaceTriStateFormat(OXTExecContext& ctxt, const OXTInterfaceTriState& p_input, OXTStringRef& r_output)
{
    if (p_input.value.isMixed())
    {
        if (!OXTStringCreateWithCString("mixed", r_output))
            ctxt.Throw();
        return;
    }

    r_output = OXTValueRetain(p_input.value.isFalse() ? kOXTFalseString : kOXTTrueString);
}

void OXTInterfaceTriStateFree(OXTExecContext& ctxt, OXTInterfaceTriState& p_input)
{
}

static OXTExecCustomTypeInfo _kOXTInterfaceTriStateTypeInfo =
{
	"Interface.TriState",
	sizeof(OXTInterfaceTriState),
	(void *)OXTInterfaceTriStateParse,
	(void *)OXTInterfaceTriStateFormat,
	(void *)OXTInterfaceTriStateFree
};

//////////

OXTExecEnumTypeElementInfo _kOXTInterfaceEncodingElementInfo[] =
{
	{ OXTnativestring, 0, true },
	{ OXTunicodestring, 1, true },
};

OXTExecEnumTypeInfo _kOXTInterfaceEncodingTypeInfo =
{
	"Interface.Encoding",
	sizeof(_kOXTInterfaceEncodingElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceEncodingElementInfo
};

//////////

OXTExecEnumTypeElementInfo _kOXTInterfaceListStyleElementInfo[] =
{
	{ "", 0, false },
	{ "disc", 1, false },
	{ "circle", 2, false },
	{ "square", 3, false },
	{ "decimal", 4, false },
	{ "lower latin", 5, false },
	{ "upper latin", 6, false },
	{ "lower roman", 7, false },
	{ "upper roman", 8, false },
	{ "skip", 9, false },
};

OXTExecEnumTypeInfo _kOXTInterfaceListStyleTypeInfo =
{
	"Interface.ListStyle",
	sizeof(_kOXTInterfaceListStyleElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceListStyleElementInfo
};

//////////

OXTExecEnumTypeElementInfo _kOXTInterfaceThemeElementInfo[] =
{
    { "", kOXTInterfaceThemeEmpty, false },
    { "native", kOXTInterfaceThemeNative, false },
    { "legacy", kOXTInterfaceThemeLegacy, false },
};

OXTExecEnumTypeInfo _kOXTInterfaceThemeTypeInfo =
{
    "Interface.Theme",
    sizeof (_kOXTInterfaceThemeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
    _kOXTInterfaceThemeElementInfo
};

//////////

OXTExecEnumTypeElementInfo _kOXTInterfaceThemeControlTypeElementInfo[] =
{
    { "", kOXTPlatformControlTypeGeneric, false },
    { "button", kOXTPlatformControlTypeButton, false },
    { "checkbox", kOXTPlatformControlTypeCheckbox, false },
    { "radiobutton", kOXTPlatformControlTypeRadioButton, false },
    { "tabbutton", kOXTPlatformControlTypeTabButton, false },
    { "tabpane", kOXTPlatformControlTypeTabPane, false },
    { "label", kOXTPlatformControlTypeLabel, false },
    { "inputfield", kOXTPlatformControlTypeInputField, false },
    { "list", kOXTPlatformControlTypeList, false },
    { "menu", kOXTPlatformControlTypeMenu, false },
    { "menuitem", kOXTPlatformControlTypeMenuItem, false },
    { "optionmenu", kOXTPlatformControlTypeOptionMenu, false },
    { "pulldownmenu", kOXTPlatformControlTypePulldownMenu, false },
    { "combobox", kOXTPlatformControlTypeComboBox, false },
    { "popupmenu", kOXTPlatformControlTypePopupMenu, false },
    { "progressbar", kOXTPlatformControlTypeProgressBar, false },
    { "scrollbar", kOXTPlatformControlTypeScrollBar, false },
    { "slider", kOXTPlatformControlTypeSlider, false },
    { "spinarrows", kOXTPlatformControlTypeSpinArrows, false },
    { "window", kOXTPlatformControlTypeWindow, false },
    { "messagebox", kOXTPlatformControlTypeMessageBox, false },
    { "richtext", kOXTPlatformControlTypeRichText, false },
    { "tooltip", kOXTPlatformControlTypeTooltip, false },
};

OXTExecEnumTypeInfo _kOXTInterfaceThemeControlTypeTypeInfo =
{
    "Interface.ControlType",
    sizeof (_kOXTInterfaceThemeControlTypeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
    _kOXTInterfaceThemeControlTypeElementInfo
};

//////////

OXTExecEnumTypeElementInfo _kOXTInterfaceScriptStatusElementInfo[] =
{
    { "compiled", kOXTInterfaceScriptStatusCompiled, false },
    { "uncompiled", kOXTInterfaceScriptStatusUncompiled, false },
    { "warning", kOXTInterfaceScriptStatusWarning, false },
    { "error", kOXTInterfaceScriptStatusError, false },
};

OXTExecEnumTypeInfo _kOXTInterfaceScriptStatusTypeInfo =
{
    "Interface.ScriptStatus",
    sizeof(_kOXTInterfaceScriptStatusElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
    _kOXTInterfaceScriptStatusElementInfo
};


////////////////////////////////////////////////////////////////////////////////

OXTExecCustomTypeInfo *kOXTInterfaceLayerTypeInfo = &_kOXTInterfaceLayerTypeInfo;
OXTExecCustomTypeInfo *kOXTInterfaceShadowTypeInfo = &_kOXTInterfaceShadowTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceTextAlignTypeInfo = &_kOXTInterfaceTextAlignTypeInfo;
OXTExecCustomTypeInfo *kOXTInterfaceTextStyleTypeInfo = &_kOXTInterfaceTextStyleTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceInkNamesTypeInfo = &_kOXTInterfaceInkNamesTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceEncodingTypeInfo = &_kOXTInterfaceEncodingTypeInfo;
OXTExecCustomTypeInfo *kOXTInterfaceTriStateTypeInfo = &_kOXTInterfaceTriStateTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceListStyleTypeInfo = &_kOXTInterfaceListStyleTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceThemeTypeInfo = &_kOXTInterfaceThemeTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceThemeControlTypeTypeInfo = &_kOXTInterfaceThemeControlTypeTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceScriptStatusTypeInfo = &_kOXTInterfaceScriptStatusTypeInfo;

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////

void OXTObject::GetId(OXTExecContext& ctxt, uint32_t& r_id)
{
	r_id = obj_id;
}

// The cards that a group is on know it by its id. (None can change while a group is edited)
static void reset_id_on_cards(OXTStack *p_stack, uint32_t p_old_id, uint32_t p_new_id)
{
	OXTCard *t_first = p_stack->getcards();
	if (t_first == nil)
		return;
	OXTCard *t_card = t_first;
	do
	{
		t_card->resetid(p_old_id, p_new_id);
		t_card = t_card->next();
	}
	while (t_card != t_first);
}

void OXTObject::SetId(OXTExecContext& ctxt, uint32_t p_new_id)
{
	if (obj_id == p_new_id)
		return;

	// MW-2010-05-18: (Silently) don't allow id == 0 - this prevents people working around the
	//   script limits, which don't come into effect on objects with 0 id.
	if (p_new_id == 0)
		return;
	
	// MW-2011-02-08: Don't allow id change if the parent is nil as this means its a template
	//   object which doesn't really have an id.
	if (!parent)
		return;
	
	OXTStack *t_stack;
	t_stack = getstack();

	if (t_stack -> isediting())
	{
		ctxt . LegacyThrow(EE_OBJECT_NOTWHILEEDITING);
		return;
	}

	// If the stack's id is less than the requested id then we are fine
	// since the stack id is always greater or equal to the highest numbered
	// control/card id. Otherwise, check the whole list of controls and cards.
	if (p_new_id <= t_stack -> getid())
	{
		if (t_stack -> getcontrolid(CT_LAYER, p_new_id) != NULL ||
			t_stack -> findcardbyid(p_new_id) != NULL)
		{
			ctxt . LegacyThrow(EE_OBJECT_IDINUSE, p_new_id);
			return;
		}
	}
	else
		t_stack -> obj_id = p_new_id;

	// If the object is a card, we have to reset all the control's data
	// id's.
	// If the object is not a card, but has a card as parent, we need to
	// reset the card's objptr id for it. (A group can be on other cards, too)
	idchanges(p_new_id);
	if (gettype() == CT_GROUP)
		reset_id_on_cards(t_stack, obj_id, p_new_id);
	else if (parent -> gettype() == CT_CARD)
		parent.GetAs<OXTCard>()->resetid(obj_id, p_new_id);

	// MW-2012-10-10: [[ IdCache ]] If the object is in the cache, then remove
	//   it since its id is changing. (A group that was ungrouped is found there alone,
	//   by the other cards that it is on)
	bool t_was_in_id_cache = m_in_id_cache;
	if (t_was_in_id_cache)
		t_stack -> uncacheobjectbyid(this);

	uint4 oldid = obj_id;
	obj_id = p_new_id;
	if (t_was_in_id_cache)
		t_stack->cacheobjectbyid(this);
	message_with_args(OXTM_id_changed, oldid, obj_id);
}

void OXTObject::SetName(OXTExecContext& ctxt, OXTStringRef p_name)
{
	bool t_success;
	t_success = true;

	// Cannot have return characters in object names.
	OXTAutoStringRef t_new_string;
	if (t_success)
		t_success = OXTStringMutableCopy(p_name, &t_new_string);
	if (t_success)
		t_success = OXTStringFindAndReplaceChar(*t_new_string, '\n', '_', kOXTStringOptionCompareExact);
		
	OXTNewAutoNameRef t_new_name;
	if (t_success)
		t_success = OXTNameCreate(*t_new_string, &t_new_name);
		
	// MW-2012-09-12; [[ Bug ]] Make sure we compare literally, otherwise can't
	//   change case of names of objects.
	if (t_success && getname() != *t_new_name)
	{
		OXTNewAutoNameRef t_old_name = getname();
		setname(*t_new_name);
		message_with_valueref_args(OXTM_name_changed, *t_old_name, getname());
	}
	
	if (t_success)
	{
		Redraw();
		return;
	}

	ctxt . Throw();
}

void OXTObject::GetAltId(OXTExecContext& ctxt, uint32_t& r_alt_id)
{
	r_alt_id = altid;
}

void OXTObject::SetAltId(OXTExecContext& ctxt, uint32_t p_new_alt_id)
{
	altid = p_new_alt_id;
}

////////////////////////////////////////////////////////////////////////////////

void OXTObject::GetLayer(OXTExecContext& ctxt, uint32_t part, OXTInterfaceLayer& r_layer)
{
	// OK-2009-03-12: [[Bug 8049]] - Fix relayering of grouped objects broken by 
	// previous fix for crash when attempting to get the layer of an object outside
	// the group being edited in edit group mode.
	
	uint2 num = 0;
	if (parent)
	{
		OXTCard *t_card;
		t_card = getcard(part);
		
		if(part != 0 && t_card == NULL)
			t_card = getstack() -> findcardbyid(part);
		
		if (t_card == NULL)
		{
			// This shouldn't happen, but rather than a crash, throw a random execution error..
			ctxt . LegacyThrow(EE_CHUNK_NOCARD);
			return;
		}
		
		t_card -> count(CT_LAYER, CT_UNDEFINED, this, num, True);
	}
	
	r_layer . layer = num;
}

void OXTObject::SetLayer(OXTExecContext& ctxt, uint32_t part, const OXTInterfaceLayer& p_layer)
{
	// OXT-Beyond: an audio or video clip belongs to a stack and is on no card,
	//   and to put it into the order of a card's controls ended the engine
	// (Nor is there a card when a function in the name of the object has deleted it, and
	// another card shares the object)
	OXTCard *t_card = parent ? getcard(part) : nil;
	if (t_card == nil || !setlayer(t_card, p_layer . layer))
		ctxt . LegacyThrow(EE_OBJECT_BADRELAYER);
}

void OXTObject::GetScript(OXTExecContext& ctxt, OXTStringRef& r_script)
{
	if (!OXTdispatcher -> cut(True))
	{
		ctxt . LegacyThrow(EE_OBJECT_NOHOME);
		return;
	}

	if (!getstack() -> iskeyed())
	{
		ctxt . LegacyThrow(EE_STACK_NOKEY);
		return;
	}

	getstack() -> unsecurescript(this);
	r_script = OXTValueRetain(_getscript());
	getstack() -> securescript(this);
}

void OXTObject::SetScript(OXTExecContext& ctxt, OXTStringRef new_script)
{
	if (!OXTdispatcher->cut(True))
	{
		ctxt . LegacyThrow(EE_OBJECT_NOHOME);
		return;
	}
	if (!getstack()->iskeyed())
	{
		ctxt . LegacyThrow(EE_STACK_NOKEY);
		return;
	}
	// OXT-Beyond: in HyperCard a script could set the script of an object
	//   whose handler was running: a button changed its own script as it
	//   was clicked, so that the next click did something else, and a stack
	//   added a handler to its own script and went on to call it. So in a
	//   HyperCard stack (OXTExecContext::IsHyperTalkCompatible) such an
	//   object takes the new script at once, for every message after, while
	//   the handlers that run go on in the old one, which the object keeps
	//   until none of them runs (OXTObjectScript::LeaveHandlers, which says
	//   where that cannot be). Every such script that a script of any other
	//   stack sets is refused as before
	if (getscriptdepth() != 0 && !(ctxt . IsHyperTalkCompatible() && m_script . LeaveHandlers()))
	{
		ctxt . LegacyThrow(EE_OBJECT_SCRIPTEXECUTING);
		return;
	}

	bool t_success;
	t_success = true;

	uint4 length;
	length = OXTStringGetLength(new_script);

	if (OXTStringIsEmpty(new_script))
		m_script . Clear();
	else
	{
		OXTAutoStringRef t_new_script;
		if (OXTStringGetNativeCharAtIndex(new_script, length - 1) != '\n')
		{
			OXTAutoStringRef t_script;
			if (t_success)
				t_success = OXTStringMutableCopy(new_script, &t_script);
			if (t_success)
				t_success = OXTStringAppendChar(*t_script, '\n');
			if (t_success)
				t_success = OXTStringCopy(*t_script, &t_new_script);
			if (!t_success)
			{
				ctxt . Throw();
				return;
			}
		}
		else
			t_new_script = new_script;
		
		setscript(*t_new_script);
		getstack() -> securescript(this);
		
		if (t_success)
		{
			if (OXTModeCanSetObjectScript(obj_id))
			{ // not template object
				m_script . Recompile();
				if (!OXTperror->isempty())
				{
                    OXTAutoStringRef t_error;
                    OXTperror -> copyasstringref(&t_error);

                    ctxt . SetTheResultToValue(*t_error);
					OXTperror->clear();
				}
				else
					ctxt . SetTheResultToEmpty();
			}
		}
	}

	if (t_success)
		return;

	ctxt . Throw();
}

void OXTObject::GetParentScript(OXTExecContext& ctxt, OXTStringRef& r_parent_script)
{
	// MW-2008-10-25: Handle the parentScript property when getting
	// If there is a parent script we return a reference string
	OXTParentScript *t_parent;
	t_parent = getparentscript();
	if (t_parent != nil)
	{
        if (t_parent -> GetObjectId() != 0)
        {
            if (OXTStringFormat(r_parent_script, "button id %d of stack \"%@\"", t_parent -> GetObjectId(),
                               t_parent -> GetObjectStack()))
            
                return;
        }
        else
        {
            if (OXTStringFormat(r_parent_script, "stack \"%@\"",
                               t_parent -> GetObjectStack()))
                
                return;
        }

		ctxt . Throw();
	}
}

void OXTObject::SetParentScript(OXTExecContext& ctxt, OXTStringRef new_parent_script)
{
    OXTObject *t_current_parent = m_script . GetBehaviorObject();
    
	// MW-2008-10-25: Add the setting logic for parent scripts. The object that
	//   the string names is found as the final target of a chunk is when that is
	//   an expression. If the object doesn't exist, the set fails.
	
	// MW-2008-11-02: [[ Bug ]] Setting the parentScript of an object to
	//   empty should unset the parent script property and not throw an
	//   error.
	if (OXTStringIsEmpty(new_parent_script))
	{
        if (t_current_parent != nil &&
            t_current_parent -> getscriptdepth() > 0)
        {
            ctxt . LegacyThrow(EE_PARENTSCRIPT_EXECUTING);
            return;
        }
        
		m_script . SetBehavior(nil);
		return;
	}

	OXTObject *t_object = nil;
	bool t_success;
	t_success = OXTObjectGetHost() -> FindObject(ctxt, new_parent_script, t_object);

	// Check to see if we are already parent-linked to t_object and if so
	// do nothing.
	if (t_current_parent == t_object)
		return;
	
	if (t_current_parent != nil &&
	    t_current_parent -> getscriptdepth() > 0)
	{
		ctxt . LegacyThrow(EE_PARENTSCRIPT_EXECUTING);
		return;
	}
	
	// Check that the object is a button or a stack.
	if (t_success &&
		t_object -> gettype() != CT_BUTTON &&
		t_object -> gettype() != CT_STACK)
		t_success = false;

	// OXT-Beyond: the templateStack is a stack that nothing can find by its
	// name, and no other stack holds it (Resolve ended the engine there)
	if (t_success && t_object == OXTTemplatesGetStack())
		t_success = false;
	
	// MW-2013-07-18: [[ Bug 11037 ]] Make sure the object isn't in the hierarchy
	//   of the parentScript.
	if (t_success)
	{
		OXTObject *t_parent_object;
		t_parent_object = t_object;
		while(t_parent_object != nil)
		{
			if (t_parent_object == this)
			{
				ctxt . LegacyThrow(EE_PARENTSCRIPT_CYCLICOBJECT);
				return;
			}
			
			OXTParentScript *t_super_parent_script;
			t_super_parent_script = t_parent_object -> getparentscript();
			if (t_super_parent_script != nil)
				t_parent_object = t_super_parent_script -> GetObject();
			else
				t_parent_object = nil;
		}
	}

	if (!t_success)
	{
		ctxt . LegacyThrow(EE_PARENTSCRIPT_BADOBJECT);
		return;
	}
		
	// We have the target object, so extract its rugged id. That is the
	// (id, stack, mainstack) triple. Note that mainstack is NULL if the
	// object lies on a mainstack.
	//
	uint32_t t_id;
	t_id = t_object -> getid();

	// If the object is a stack, then it has an id of zero.
	if (t_object -> gettype() == CT_STACK)
		t_id = 0;
	
	OXTNameRef t_stack;
	t_stack = t_object -> getstack() -> getname();

	// Now attempt to acquire a parent script use object. This can only
	// fail if memory is exhausted, so in this case just return an error
	// stat.
	OXTParentScriptUse *t_use;
	t_use = OXTParentScript::Acquire(this, t_id, t_stack);
	t_success = t_use != nil;

	// MW-2013-05-30: [[ InheritedPscripts ]] Make sure we resolve the the
	//   parent script as pointing to the object (so Inherit works correctly).
	// OXT-Beyond: one of the object's own behaviors can have it for its behavior by
	//   its name alone so far
	if (t_success && !t_use -> GetParent() -> Resolve(t_object))
	{
		t_use -> Release();
		ctxt . LegacyThrow(EE_PARENTSCRIPT_CYCLICOBJECT);
		return;
	}
	
	// MW-2013-05-30: [[ InheritedPscripts ]] Next we have to ensure the
	//   inheritence hierarchy is in place (The inherit call will create
	//   super-uses, and will return false if there is not enough memory).
	if (t_success)
		t_success = t_use -> Inherit();

	// We have succeeded in creating a new use of an object as a parent
	// script, so now release the old parent script this object points
	// to (if any) and install the new one.
	m_script . SetBehavior(t_use);

	// MW-2013-05-30: [[ InheritedPscripts ]] Make sure we update all the
	//   uses of this object if it is being used as a parentScript. This
	//   is because the inheritence hierarchy has been updated and so the
	//   super_use chains need to be remade.
	if (t_success && getisparentscript())
		t_success = OXTParentScript::Reinherit(this);

	if (t_success)
		return;

	ctxt . Throw();
}

void OXTObject::GetNumber(OXTExecContext& ctxt, uint32_t part, uinteger_t& r_number)
{
	uint2 num;
	OXTCard *t_card = getcard(part);
	if (t_card == nil)
	{
		// (As in GetLayer)
		ctxt . LegacyThrow(EE_CHUNK_NOCARD);
		return;
	}
	if (getstack() -> hcaddress())
	{
		if (parent -> gettype() == CT_CARD)
			t_card -> count(gettype(), CT_CARD, this, num, True);
		else
			t_card -> count(gettype(), CT_BACKGROUND, this, num, True);
	}
	else
		t_card -> count(gettype(), CT_UNDEFINED, this, num, True);

	r_number = num;
}

bool OXTObject::GetPixel(OXTExecContext& ctxt, Properties which, bool effective, uinteger_t& r_pixel)
{
    OXTInterfaceNamedColor t_color;
    OXTInterfaceNamedColorInit(ctxt, t_color);
    
    // Change the property name from *Pixel to *Color
    Properties t_which;
    t_which = Properties(which - P_FORE_PIXEL + P_FORE_COLOR);
    
    if (GetColor(ctxt, t_which, effective, t_color))
    {
        r_pixel = OXTColorGetPixel(t_color.color) & 0x00FFFFFF;
        
        OXTInterfaceNamedColorFree(ctxt, t_color);
        return true;
    }
    
    return false;
}

void OXTObject::SetPixel(OXTExecContext& ctxt, Properties which, uinteger_t pixel)
{
	uint2 i;
	if (!getcindex(which - P_FORE_PIXEL, i))
		i = createcindex(which - P_FORE_PIXEL);

	OXTColorSetPixel(colors[i], pixel);
	if (colornames[i] != nil)
	{
		OXTValueRelease(colornames[i]);
		colornames[i] = nil;
	}
	
	Redraw();
}

void OXTObject::GetEffectiveForePixel(OXTExecContext& ctxt, uinteger_t& r_pixel)
{
	GetPixel(ctxt, P_FORE_PIXEL, true, r_pixel);
}

void OXTObject::GetForePixel(OXTExecContext& ctxt, uinteger_t*& r_pixel)
{
	if (GetPixel(ctxt, P_FORE_PIXEL, false, *r_pixel))
		return;

	r_pixel = nil;
}

void OXTObject::SetForePixel(OXTExecContext& ctxt, uinteger_t* pixel)
{
	if (pixel != nil)
		SetPixel(ctxt, P_FORE_PIXEL, *pixel);
}

void OXTObject::GetEffectiveBackPixel(OXTExecContext& ctxt, uinteger_t& r_pixel)
{
	GetPixel(ctxt, P_BACK_PIXEL, true, r_pixel);
}

void OXTObject::GetBackPixel(OXTExecContext& ctxt, uinteger_t*& r_pixel)
{
	if (GetPixel(ctxt, P_BACK_PIXEL, false, *r_pixel))
		return;

	r_pixel = nil;
}

void OXTObject::SetBackPixel(OXTExecContext& ctxt, uinteger_t* pixel)
{
	if (pixel != nil)
		SetPixel(ctxt, P_BACK_PIXEL, *pixel);
}

void OXTObject::GetEffectiveHilitePixel(OXTExecContext& ctxt, uinteger_t& r_pixel)
{
	GetPixel(ctxt, P_HILITE_PIXEL, true, r_pixel);
}

void OXTObject::GetHilitePixel(OXTExecContext& ctxt, uinteger_t*& r_pixel)
{
	if (GetPixel(ctxt, P_HILITE_PIXEL, false, *r_pixel))
		return;

	r_pixel = nil;
}

void OXTObject::SetHilitePixel(OXTExecContext& ctxt, uinteger_t* pixel)
{
	if (pixel != nil)
		SetPixel(ctxt, P_HILITE_PIXEL, *pixel);
}

void OXTObject::GetEffectiveBorderPixel(OXTExecContext& ctxt, uinteger_t& r_pixel)
{
	GetPixel(ctxt, P_BORDER_PIXEL, true, r_pixel);
}

void OXTObject::GetBorderPixel(OXTExecContext& ctxt, uinteger_t*& r_pixel)
{
	if (GetPixel(ctxt, P_BORDER_PIXEL, false, *r_pixel))
		return;

	r_pixel = nil;
}

void OXTObject::SetBorderPixel(OXTExecContext& ctxt, uinteger_t* pixel)
{
	if (pixel != nil)
		SetPixel(ctxt, P_BORDER_PIXEL, *pixel);
}

void OXTObject::GetEffectiveTopPixel(OXTExecContext& ctxt, uinteger_t& r_pixel)
{
	GetPixel(ctxt, P_TOP_PIXEL, true, r_pixel);
}

void OXTObject::GetTopPixel(OXTExecContext& ctxt, uinteger_t*& r_pixel)
{
	if (GetPixel(ctxt, P_TOP_PIXEL, false, *r_pixel))
		return;

	r_pixel = nil;
}

void OXTObject::SetTopPixel(OXTExecContext& ctxt, uinteger_t* pixel)
{
	if (pixel != nil)
		SetPixel(ctxt, P_TOP_PIXEL, *pixel);
}

void OXTObject::GetEffectiveBottomPixel(OXTExecContext& ctxt, uinteger_t& r_pixel)
{
	GetPixel(ctxt, P_BOTTOM_PIXEL, true, r_pixel);
}

void OXTObject::GetBottomPixel(OXTExecContext& ctxt, uinteger_t*& r_pixel)
{
	if (GetPixel(ctxt, P_BOTTOM_PIXEL, false, *r_pixel))
		return;

	r_pixel = nil;
}

void OXTObject::SetBottomPixel(OXTExecContext& ctxt, uinteger_t* pixel)
{
	if (pixel != nil)
		SetPixel(ctxt, P_BOTTOM_PIXEL, *pixel);
}

void OXTObject::GetEffectiveShadowPixel(OXTExecContext& ctxt, uinteger_t& r_pixel)
{
	GetPixel(ctxt, P_SHADOW_PIXEL, true, r_pixel);
}

void OXTObject::GetShadowPixel(OXTExecContext& ctxt, uinteger_t*& r_pixel)
{
	if (GetPixel(ctxt, P_SHADOW_PIXEL, false, *r_pixel))
		return;

	r_pixel = nil;
}

void OXTObject::SetShadowPixel(OXTExecContext& ctxt, uinteger_t* pixel)
{
	if (pixel != nil)
		SetPixel(ctxt, P_SHADOW_PIXEL, *pixel);
}

void OXTObject::GetEffectiveFocusPixel(OXTExecContext& ctxt, uinteger_t& r_pixel)
{
	GetPixel(ctxt, P_FOCUS_PIXEL, true, r_pixel);
}

void OXTObject::GetFocusPixel(OXTExecContext& ctxt, uinteger_t*& r_pixel)
{
	if (GetPixel(ctxt, P_FOCUS_PIXEL, false, *r_pixel))
		return;

	r_pixel = nil;
}

void OXTObject::SetFocusPixel(OXTExecContext& ctxt, uinteger_t* pixel)
{
	if (pixel != nil)
		SetPixel(ctxt, P_FOCUS_PIXEL, *pixel);
}
////////////////////////////////////////////////////////////////////////////////

void OXTObject::GetPenBackColor(OXTExecContext& ctxt, OXTValueRef& r_value)
{
	// OXT-Beyond: the property does nothing, but a read of it must still
	// give a value: left unset, "the penBack of button 1" crashed the engine
	// (LiveCode Community 9.6.3 too). Empty, as the global penBack gives.
	r_value = OXTValueRetain(kOXTEmptyString);
}

void OXTObject::SetPenBackColor(OXTExecContext& ctxt, OXTValueRef r_value)
{
	// NO OP
}

void OXTObject::SetColor(OXTExecContext& ctxt, int index, const OXTInterfaceNamedColor& p_color)
{
	uint2 i, j;
	if (p_color . name != nil && OXTStringIsEmpty(p_color . name))
	{
		if (getcindex(index, i))
			destroycindex(index, i);
	}
	else
	{
		if (!getcindex(index, i))
		{
			i = createcindex(index);
			colors[i].red = colors[i].green = colors[i].blue = 0;
		}
		set_interface_color(colors[i], colornames[i], p_color);

		j = i;
		if (getpindex(index, j))
		{
			if (opened)
				OXTPatternFree(patterns[j].pattern);
			destroypindex(index, j);
		}
	}
}

bool OXTObject::GetColor(OXTExecContext& ctxt, Properties which, bool effective, OXTInterfaceNamedColor& r_color, bool recursive)
{
	uint2 i;
	if (getcindex(which - P_FORE_COLOR, i))
	{
		get_interface_color(colors[i], colornames[i], r_color);
        
		return true;
	}
	else if (effective)
    {
        bool t_found;
        t_found = false;
        
        if (parent)
            t_found = parent -> GetColor(ctxt, which, effective, r_color, true);
        
        if (!t_found && !recursive)
        {
            // Look up the colour using the theming API
            OXTPlatformControlType t_control_type;
            OXTPlatformControlPart t_control_part;
            OXTPlatformControlState t_control_state;
            OXTPlatformThemeProperty t_control_prop;
            OXTPlatformThemePropertyType t_control_prop_type;
            if (getthemeselectorsforprop(which, t_control_type, t_control_part, t_control_state, t_control_prop, t_control_prop_type))
            {
                OXTColor t_color;
                if (OXTPlatformGetControlThemePropColor(t_control_type, t_control_part, t_control_state, t_control_prop, t_color))
                {
                    // OXT-Beyond: the colour the words are drawn in, black
                    // where an old stack's field or button has a light
                    // colour in the dark appearance (getlegacywords)
                    if (which == P_FORE_COLOR)
                        getlegacywords(DI_FORE, CONTEXT_TYPE_SCREEN, t_color);
                    t_found = true;
                    r_color.color = t_color;
                    r_color.name = nil;
                }

            }
            
            // Only fall back to the dispatcher's default colours if theming failed
            if (!t_found)
                t_found = OXTdispatcher -> GetColor(ctxt, which, effective, r_color);
        }
        
        return t_found;
    }
	else
	{
		r_color . name = OXTValueRetain(kOXTEmptyString);
		return true;
	}

	return false;
}

void OXTObject::GetForeColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	if (GetColor(ctxt, P_FORE_COLOR, false, r_color))
		return;

	ctxt . Throw();
}

void OXTObject::SetForeColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color)
{
	SetColor(ctxt, DI_FORE, color);
	Redraw();
}

void OXTObject::GetEffectiveForeColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	GetColor(ctxt, P_FORE_COLOR, true, r_color);
}

void OXTObject::GetBackColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	if (GetColor(ctxt, P_BACK_COLOR, false, r_color))
		return;

	ctxt . Throw();
}

void OXTObject::SetBackColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color)
{
	SetColor(ctxt, DI_BACK, color);
	Redraw();
}

void OXTObject::GetEffectiveBackColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	GetColor(ctxt, P_BACK_COLOR, true, r_color);
}

void OXTObject::GetHiliteColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	if (GetColor(ctxt, P_HILITE_COLOR, false, r_color))
		return;

	ctxt . Throw();
}

void OXTObject::SetHiliteColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color)
{
	SetColor(ctxt, P_HILITE_COLOR - P_FORE_COLOR, color);
	Redraw();
}

void OXTObject::GetEffectiveHiliteColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	GetColor(ctxt, P_HILITE_COLOR, true, r_color);
}

void OXTObject::GetBorderColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	if (GetColor(ctxt, P_BORDER_COLOR, false, r_color))
		return;

	ctxt . Throw();
}

void OXTObject::SetBorderColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color)
{
	SetColor(ctxt, P_BORDER_COLOR - P_FORE_COLOR, color);
	Redraw();
}

void OXTObject::GetEffectiveBorderColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	GetColor(ctxt, P_BORDER_COLOR, true, r_color);
}

void OXTObject::GetTopColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	if (GetColor(ctxt, P_TOP_COLOR, false, r_color))
		return;

	ctxt . Throw();
}

void OXTObject::SetTopColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color)
{
	SetColor(ctxt, P_TOP_COLOR - P_FORE_COLOR, color);
	Redraw();
}

void OXTObject::GetEffectiveTopColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	GetColor(ctxt, P_TOP_COLOR, true, r_color);
}

void OXTObject::GetBottomColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	if (GetColor(ctxt, P_BOTTOM_COLOR, false, r_color))
		return;

	ctxt . Throw();
}

void OXTObject::SetBottomColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color)
{
	SetColor(ctxt, P_BOTTOM_COLOR - P_FORE_COLOR, color);
	Redraw();
}

void OXTObject::GetEffectiveBottomColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	GetColor(ctxt, P_BOTTOM_COLOR, true, r_color);
}

void OXTObject::GetShadowColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	if (GetColor(ctxt, P_SHADOW_COLOR, false, r_color))
		return;

	ctxt . Throw();
}

void OXTObject::SetShadowColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color)
{
	SetColor(ctxt, P_SHADOW_COLOR - P_FORE_COLOR, color);
	Redraw();
}

void OXTObject::GetEffectiveShadowColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	GetColor(ctxt, P_SHADOW_COLOR, true, r_color);
}

void OXTObject::GetFocusColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	if (GetColor(ctxt, P_FOCUS_COLOR, false, r_color))
		return;

	ctxt . Throw();
}

void OXTObject::SetFocusColor(OXTExecContext& ctxt, const OXTInterfaceNamedColor& color)
{
	SetColor(ctxt, P_FOCUS_COLOR - P_FORE_COLOR, color);
	Redraw();
}

void OXTObject::GetEffectiveFocusColor(OXTExecContext& ctxt, OXTInterfaceNamedColor& r_color)
{
	GetColor(ctxt, P_FOCUS_COLOR, true, r_color);
}

bool OXTObject::GetColors(OXTExecContext& ctxt, bool effective, OXTStringRef& r_colors)
{
	bool t_success;
	t_success = true;

	OXTAutoListRef t_color_list;
	if (t_success)
		t_success = OXTListCreateMutable('\n', &t_color_list);

	if (t_success)
	{
		for (uint2 p = P_FORE_COLOR; p <= P_FOCUS_COLOR; p++)
		{
			OXTInterfaceNamedColor t_color;
			OXTAutoStringRef t_color_string;
			t_success = GetColor(ctxt, (Properties)p, effective, t_color);
			if (t_success)
			{
				OXTInterfaceNamedColorFormat(ctxt, t_color, &t_color_string);
				OXTInterfaceNamedColorFree(ctxt, t_color);
				t_success = !ctxt . HasError();
			}
			if (t_success)
				t_success = OXTListAppend(*t_color_list, *t_color_string);

			if (!t_success)
				break;
		}
	}

	if (t_success)
		t_success = OXTListCopyAsString(*t_color_list, r_colors);

	return t_success;
}

void OXTObject::GetColors(OXTExecContext& ctxt, OXTStringRef& r_colors)
{
	if (GetColors(ctxt, false, r_colors))
		return;

	ctxt. Throw();
}

void OXTObject::SetColors(OXTExecContext& ctxt, OXTStringRef p_input)
{
	bool t_success;
	t_success = true;

	uindex_t t_old_offset = 0;
	uindex_t t_new_offset = 0;
	uindex_t t_length;
	t_length = OXTStringGetLength(p_input);

	for (uint2 index = DI_FORE; index <= DI_FOCUS; index++)
	{
		OXTAutoStringRef t_color_string;
		if (!OXTStringFirstIndexOfChar(p_input, '\n', t_old_offset, kOXTCompareExact, t_new_offset))
			t_new_offset = t_length;
		
		// PM-2015-12-02: [[ Bug 16524 ]] Make sure empty lines reset color props
		if (t_new_offset == t_old_offset)
		{
			uint2 i;
			if (getcindex(index, i))
				destroycindex(index, i);
		}
		else if (t_new_offset > t_old_offset)
		{
			OXTInterfaceNamedColor t_color;
			t_success = OXTStringCopySubstring(p_input, OXTRangeMakeMinMax(t_old_offset, t_new_offset), &t_color_string);
			if (t_success)
			{
				OXTInterfaceNamedColorParse(ctxt, *t_color_string, t_color);
				t_success = !ctxt . HasError();
			}
			if (t_success)
			{
				uint2 i, j;
				if (getpindex(index, j))
				{
					if (opened)
						OXTPatternFree(patterns[j].pattern);
					destroypindex(index, j);
				}
				if (!getcindex(index, i))
				{
					i = createcindex(index);
					colors[i] = t_color . color;
					colornames[i] = t_color . name == nil ? nil : OXTValueRetain(t_color . name);
				}
				else
				{
					if (colornames[i] != nil)
					{
						OXTValueRelease(colornames[i]);
						colornames[i] = nil;
					}
					if (opened)
					{
						colors[i] = t_color . color;
					}
					colornames[i] = t_color . name == nil ? nil : OXTValueRetain(t_color . name);
				}
				OXTInterfaceNamedColorFree(ctxt, t_color);
			}
		}
		t_old_offset = t_new_offset + 1;
		if (t_old_offset > t_length)
			break;
	}

	if (t_success)
	{
		Redraw();
		return;
	}

	ctxt . Throw();	
}

void OXTObject::GetEffectiveColors(OXTExecContext& ctxt, OXTStringRef& r_colors)
{
	if (GetColors(ctxt, true, r_colors))
		return;

	ctxt. Throw();
}

////////////////////////////////////////////////////////////////////////////////

bool OXTObject::GetPattern(OXTExecContext& ctxt, Properties which, bool effective, uinteger_t*& r_pattern)
{
    uint2 i;
    if (getpindex(which - P_FORE_PATTERN, i))
    {
        if (patterns[i].id <= PI_END && patterns[i].id >= PI_PATTERNS)
            *r_pattern = patterns[i].id - PI_PATTERNS;
        else
            *r_pattern = patterns[i].id;
        return true;
    }
    else
    {
        if (effective)
        {
            if (parent)
                return parent->GetPattern(ctxt, which, effective, r_pattern);
            else
            {
                // AL-2014-11-18: [[ Bug 14055 ]] Effective pattern needs to be optional as
                //  exisiting behavior is to return empty for no pattern
                OXTdispatcher -> GetDefaultPattern(ctxt, r_pattern);
                return true;
            }
        }
    }
    
    return false;
}

void OXTObject::SetPattern(OXTExecContext& ctxt, uint2 p_new_pixmap, uint4* p_new_id)
{
    uint2 i;
    bool t_isopened;
    t_isopened = (opened != 0) || (gettype() == CT_STACK && static_cast<OXTStack*>(this)->getextendedstate(ECS_ISEXTRAOPENED));
    if (p_new_id == nil || *p_new_id == 0)
    {
        if (getpindex(p_new_pixmap, i))
        {
            if (t_isopened)
                OXTPatternFree(patterns[i].pattern);
            destroypindex(p_new_pixmap, i);
        }
    }
    else
    {
        if (!getpindex(p_new_pixmap, i))
            i = createpindex(p_new_pixmap);
        else
            if (t_isopened)
                OXTPatternFree(patterns[i].pattern);
        if (*p_new_id <= PI_END - PI_PATTERNS)
            *p_new_id += PI_PATTERNS;
        patterns[i].id = *p_new_id;
        if (t_isopened)
            patterns[i].pattern = OXTPatternAllocate(patterns[i].id, this);
        if (getcindex(p_new_pixmap, i))
            destroycindex(p_new_pixmap, i);
    }
}

void OXTObject::GetPenPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern)
{
    r_pattern = nil;
}

void OXTObject::SetPenPattern(OXTExecContext& ctxt, uinteger_t* pattern)
{
    SetPattern(ctxt, DI_FORE, pattern);
    Redraw();
}

void OXTObject::GetForePattern(OXTExecContext& ctxt, uinteger_t*& r_pattern)
{
    if (GetPattern(ctxt, P_FORE_PATTERN, false, r_pattern))
        return;
    
    r_pattern = nil;
}

void OXTObject::SetForePattern(OXTExecContext& ctxt, uinteger_t* pattern)
{
    SetPattern(ctxt, DI_FORE, pattern);
    Redraw();
}

void OXTObject::GetEffectiveForePattern(OXTExecContext& ctxt, uinteger_t*& r_pattern)
{
    GetPattern(ctxt, P_FORE_PATTERN, true, r_pattern);
}

void OXTObject::GetBackPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern)
{
    if (GetPattern(ctxt, P_BACK_PATTERN, false, r_pattern))
        return;
    
    r_pattern = nil;
}

void OXTObject::SetBackPattern(OXTExecContext& ctxt, uinteger_t* pattern)
{
    SetPattern(ctxt, DI_BACK, pattern);
    Redraw();
}

void OXTObject::GetEffectiveBackPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern)
{
    GetPattern(ctxt, P_BACK_PATTERN, true, r_pattern);
}

void OXTObject::GetHilitePattern(OXTExecContext& ctxt, uinteger_t*& r_pattern)
{
    if (GetPattern(ctxt, P_HILITE_PATTERN, false, r_pattern))
        return;
    
    r_pattern = nil;
}

void OXTObject::SetHilitePattern(OXTExecContext& ctxt, uinteger_t* pattern)
{
    SetPattern(ctxt, P_HILITE_PATTERN - P_FORE_PATTERN, pattern);
    Redraw();
}

void OXTObject::GetEffectiveHilitePattern(OXTExecContext& ctxt, uinteger_t*& r_pattern)
{
    GetPattern(ctxt, P_HILITE_PATTERN, true, r_pattern);
}

void OXTObject::GetBorderPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern)
{
    if (GetPattern(ctxt, P_BORDER_PATTERN, false, r_pattern))
        return;
    
    r_pattern = nil;
}

void OXTObject::SetBorderPattern(OXTExecContext& ctxt, uinteger_t* pattern)
{
    SetPattern(ctxt, P_BORDER_PATTERN - P_FORE_PATTERN, pattern);
    Redraw();
}

void OXTObject::GetEffectiveBorderPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern)
{
    GetPattern(ctxt, P_BORDER_PATTERN, true, r_pattern);
}

void OXTObject::GetTopPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern)
{
    if (GetPattern(ctxt, P_TOP_PATTERN, false, r_pattern))
        return;
    
    r_pattern = nil;
}

void OXTObject::SetTopPattern(OXTExecContext& ctxt, uinteger_t* pattern)
{
    SetPattern(ctxt, P_TOP_PATTERN - P_FORE_PATTERN, pattern);
    Redraw();
}

void OXTObject::GetEffectiveTopPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern)
{
    GetPattern(ctxt, P_TOP_PATTERN, true, r_pattern);
}

void OXTObject::GetBottomPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern)
{
    if (GetPattern(ctxt, P_BOTTOM_PATTERN, false, r_pattern))
        return;
    
    r_pattern = nil;
}

void OXTObject::SetBottomPattern(OXTExecContext& ctxt, uinteger_t* pattern)
{
    SetPattern(ctxt, P_BOTTOM_PATTERN - P_FORE_PATTERN, pattern);
    Redraw();
}

void OXTObject::GetEffectiveBottomPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern)
{
    GetPattern(ctxt, P_BOTTOM_PATTERN, true, r_pattern);
}

void OXTObject::GetShadowPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern)
{
    if (GetPattern(ctxt, P_SHADOW_PATTERN, false, r_pattern))
        return;
    
    r_pattern = nil;
}

void OXTObject::SetShadowPattern(OXTExecContext& ctxt, uinteger_t* pattern)
{
    SetPattern(ctxt, P_SHADOW_PATTERN - P_FORE_PATTERN, pattern);
    Redraw();
}

void OXTObject::GetEffectiveShadowPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern)
{
    GetPattern(ctxt, P_SHADOW_PATTERN, true, r_pattern);
}

void OXTObject::GetFocusPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern)
{
    if (GetPattern(ctxt, P_FOCUS_PATTERN, false, r_pattern))
        return;
    
    r_pattern = nil;
}

void OXTObject::SetFocusPattern(OXTExecContext& ctxt, uinteger_t* pattern)
{
    SetPattern(ctxt, P_FOCUS_PATTERN - P_FORE_PATTERN, pattern);
    Redraw();
}

void OXTObject::GetEffectiveFocusPattern(OXTExecContext& ctxt, uinteger_t*& r_pattern)
{
    GetPattern(ctxt, P_FOCUS_PATTERN, true, r_pattern);
}

bool OXTObject::GetPatterns(OXTExecContext& ctxt, bool effective, OXTStringRef& r_patterns)
{
    bool t_success;
    t_success = true;
    
    OXTAutoListRef t_pattern_list;
    if (t_success)
        t_success = OXTListCreateMutable('\n', &t_pattern_list);
    
    if (t_success)
    {
        uinteger_t *t_id_ptr;
        for (uint2 p = P_FORE_PATTERN; p <= P_FOCUS_PATTERN; p++)
        {
            uinteger_t t_id;
            t_id_ptr = &t_id;
            
            OXTAutoStringRef t_pattern;
            if (GetPattern(ctxt, (Properties)p, effective, t_id_ptr) && t_id_ptr != nil)
                t_success = OXTStringFormat(&t_pattern, "%d", t_id) && OXTListAppend(*t_pattern_list, *t_pattern);
            else
                t_success = OXTListAppend(*t_pattern_list, kOXTEmptyString);
        }
    }
    
    if (t_success)
        t_success = OXTListCopyAsString(*t_pattern_list, r_patterns);
    
    return t_success;
}

void OXTObject::GetPatterns(OXTExecContext& ctxt, OXTStringRef& r_patterns)
{
	if (GetPatterns(ctxt, false, r_patterns))
		return;

	ctxt . Throw();
}

void OXTObject::SetPatterns(OXTExecContext& ctxt, OXTStringRef p_patterns)
{
	bool t_success;
	t_success = true;

	uindex_t t_old_offset = 0;
	uindex_t t_new_offset = 0;
	uindex_t t_length;
	t_length = OXTStringGetLength(p_patterns);

	for (uint2 p = P_FORE_PATTERN; p <= P_FOCUS_PATTERN; p++)
	{
		OXTAutoStringRef t_pattern;
		uint4 t_id;
		if (!OXTStringFirstIndexOfChar(p_patterns, '\n', t_old_offset, kOXTCompareExact, t_new_offset))
			t_new_offset = t_length;
		
		if (t_new_offset > t_old_offset)
		{
			t_success = OXTStringCopySubstring(p_patterns, OXTRangeMakeMinMax(t_old_offset, t_new_offset), &t_pattern);
			if (t_success)
				t_success = OXTU_stoui4(*t_pattern, t_id);
			if (t_success)
				SetPattern(ctxt, (Properties)p - P_FORE_PATTERN, &t_id);
		}
		t_old_offset = t_new_offset + 1;
		if (t_old_offset > t_length)
			break;
	}

	if (t_success)
	{
		Redraw();
		return;
	}

	ctxt . Throw();
}

void OXTObject::GetEffectivePatterns(OXTExecContext& ctxt, OXTStringRef& r_patterns)
{
	if (GetPatterns(ctxt, true, r_patterns))
		return;

	ctxt . Throw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTObject::GetLockLocation(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_LOCK_LOCATION);
}

void OXTObject::SetLockLocation(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_LOCK_LOCATION))
		Redraw();
}

////////////////////////////////////////////////////////////////////////////////

bool OXTObject::TextPropertyMapFont()
{
	// MW-2013-03-06: [[ Bug 10698 ]] When a text property is set on a stack we
	//   must recomputefonts() due to substacks. However, substacks can be open
	//   independently of their mainstacks which causes a problem for font mapping.
	//   If we map the font after setting attributes, we won't be able to tell if
	//   the concrete font has changed. Therefore, we map here if not mapped and
	//   then unmap afterwards (only stacks need this - for all other objects
	//   child open => parent open).
	// MW-2013-03-21: [[ Bug ]] The templateStack has no parent, so probably best
	//   *not* to attempt to mapfonts on it!
	// MW-2013-03-28: [[ Bug 10791 ]] Exceptions to every rule - the home stack
	//   can be open but with no font...
	if ((opened == 0 || m_font == nil) && gettype() == CT_STACK && parent)
	{
		mapfont();
		return true;
	}
	
	return false;
}

void OXTObject::TextPropertyUnmapFont(bool p_unmap)
{
	if (p_unmap)
		unmapfont();
}

// OXT-Beyond: in a HyperCard stack (OXTExecContext::IsHyperTalkCompatible),
//   reading a text property of an object that has none of its own gives
//   the one it uses, as HyperCard, where every button and field had its
//   own, gave it: textFont, textSize, textStyle and textHeight here, and
//   those of a field's text in exec-interface-field-chunk.cpp. Elsewhere it
//   is empty, as before. The import leaves out the font, size and style of
//   a button or field whose font is not in the stack's font table and that
//   is 12 point and plain (most of the buttons of many stacks), a script
//   makes objects with none, and setting the textSize sets the textHeight
//   to none, where in HyperCard it set it to the one for that size.
void OXTObject::GetTextHeight(OXTExecContext& ctxt, uinteger_t*& r_height)
{
	if (fontheight != 0)
	{
		uinteger_t height;
		height = (uinteger_t)gettextheight();
		*r_height = height;
	}
	else if (ctxt . IsHyperTalkCompatible())
		*r_height = (uinteger_t)gettextheight();
	else
		r_height = nil;
}

void OXTObject::SetTextHeight(OXTExecContext& ctxt, uinteger_t* height)
{
	bool t_unmap_font = TextPropertyMapFont();
	
	fontheight = height == nil ? 0 : *height;
	recompute();
	
	TextPropertyUnmapFont(t_unmap_font);
	
	Redraw();
}

void OXTObject::GetEffectiveTextHeight(OXTExecContext& ctxt, uinteger_t& r_height)
{
	r_height = gettextheight();
}

void OXTObject::GetTextAlign(OXTExecContext& ctxt, intenum_t*& r_align)
{
	intenum_t align;
	align = (intenum_t)(flags & F_ALIGNMENT);
	*r_align = align;
}

void OXTObject::SetTextAlign(OXTExecContext& ctxt, intenum_t* align)
{
	flags &= ~F_ALIGNMENT;
	if (align == nil)
		flags |= F_ALIGN_LEFT;
	else
		flags |= *align;

	Redraw();
}

void OXTObject::GetEffectiveTextAlign(OXTExecContext& ctxt, intenum_t& r_align)
{
	r_align = (flags & F_ALIGNMENT);
}

void OXTObject::GetTextFont(OXTExecContext& ctxt, OXTStringRef& r_font)
{
	if ((m_font_flags & FF_HAS_TEXTFONT) == 0)
	{
		// OXT-Beyond: the one it uses, in a HyperCard stack (GetTextHeight)
		if (ctxt . IsHyperTalkCompatible())
			GetEffectiveTextFont(ctxt, r_font);
		return;
	}

    uint2 fontsize, fontstyle;
    OXTNameRef fontname;
    getfontattsnew(fontname, fontsize, fontstyle);
    r_font = OXTValueRetain(OXTNameGetString(fontname));
}

void OXTObject::SetTextFont(OXTExecContext& ctxt, OXTStringRef font)
{
	bool t_redraw = false;
	
	bool t_unmap_font = TextPropertyMapFont();

	OXTNewAutoNameRef t_font_name;

	bool t_success;
	t_success = true;
	
	if (font != nil)
	{
		uindex_t t_comma;
        OXTAutoStringRef t_newfont;
        if (OXTStringFirstIndexOfChar(font, ',', 0, kOXTCompareExact, t_comma))
        {
            t_success = OXTStringCopySubstring(font, OXTRangeMake(0, t_comma), &t_newfont) && OXTNameCreate(*t_newfont, &t_font_name);
             
        }
        else
            t_success = OXTNameCreate(font, &t_font_name);
	}

	if (t_success)
	{
		uint32_t t_font_flags;
		t_font_flags = 0;
		t_font_flags |= FF_HAS_TEXTFONT;

		setfontattrs(t_font_flags, *t_font_name, 0, 0);
		
		// MW-2012-12-14: [[ Bug ]] If this object is a stack, always recompute fonts
		//   to ensure substacks update properly.
		// MW-2013-03-21: [[ Bug ]] Unless its the templateStack (parent == nil) in which
		//   case we don't want to do any font recomputation.
		if ((gettype() == CT_STACK && parent) || opened)
		{
			if (recomputefonts(parent -> getfontref()))
			{
				recompute();
				t_redraw = true;
			}
		}
	}

	TextPropertyUnmapFont(t_unmap_font);
	
	if (t_redraw)
		Redraw();
	
	if (t_success)
		return;
	
	ctxt . Throw();
}

void OXTObject::GetEffectiveTextFont(OXTExecContext& ctxt, OXTStringRef& r_font)
{
    uint2 fontsize, fontstyle;
    OXTNameRef fontname;
    getfontattsnew(fontname, fontsize, fontstyle);
    r_font = OXTValueRetain(OXTNameGetString(fontname));
}

void OXTObject::GetTextSize(OXTExecContext& ctxt, uinteger_t*& r_size)
{
	if ((m_font_flags & FF_HAS_TEXTSIZE) == 0)
    {
		// OXT-Beyond: the one it uses, in a HyperCard stack (GetTextHeight)
		if (ctxt . IsHyperTalkCompatible())
		{
			uinteger_t t_size;
			GetEffectiveTextSize(ctxt, t_size);
			*r_size = t_size;
			return;
		}
        r_size = nil;
		return;
    }

	uint2 fontsize, fontstyle;
	OXTNameRef fontname;
	getfontattsnew(fontname, fontsize, fontstyle);
	uinteger_t size;
	size = (uinteger_t)fontsize;
	*r_size = size;
}

void OXTObject::SetTextSize(OXTExecContext& ctxt, uinteger_t* size)
{
	bool t_redraw = false;
	
	bool t_unmap_font = TextPropertyMapFont();

	uint2 fontsize;
	fontsize = size != nil ? *size : 0;

	uint32_t t_font_flags;
	t_font_flags = 0;
	t_font_flags |= FF_HAS_TEXTSIZE;
	setfontattrs(t_font_flags, nil, fontsize, 0);

	fontheight = 0;

	// MW-2012-12-14: [[ Bug ]] If this object is a stack, always recompute fonts
	//   to ensure substacks update properly.
	// MW-2013-03-21: [[ Bug ]] Unless its the templateStack (parent == nil) in which
	//   case we don't want to do any font recomputation.
	if ((gettype() == CT_STACK && parent) || opened)
	{
		if (recomputefonts(parent -> getfontref()))
		{
			recompute();
			t_redraw = true;
		}
	}

	TextPropertyUnmapFont(t_unmap_font);
	
	if (t_redraw)
		Redraw();
}

void OXTObject::GetEffectiveTextSize(OXTExecContext& ctxt, uinteger_t& r_size)
{
    uint2 fontsize, fontstyle;
    OXTNameRef fontname;
    getfontattsnew(fontname, fontsize, fontstyle);
    r_size = fontsize;
}

void OXTObject::GetTextStyle(OXTExecContext& ctxt, OXTInterfaceTextStyle& r_style)
{
	if ((m_font_flags & FF_HAS_TEXTSTYLE) == 0)
    {
		// OXT-Beyond: the one it uses, in a HyperCard stack (GetTextHeight)
		if (ctxt . IsHyperTalkCompatible())
		{
			GetEffectiveTextStyle(ctxt, r_style);
			return;
		}
        r_style . style = 0;
		return;
    }

	uint2 fontsize, fontstyle;
	OXTNameRef fontname;
	getfontattsnew(fontname, fontsize, fontstyle);
	r_style . style = fontstyle;
}

void OXTObject::SetTextStyle(OXTExecContext& ctxt, const OXTInterfaceTextStyle& p_style)
{
	bool t_redraw = false;
	
	bool t_unmap_font = TextPropertyMapFont();

	OXTNameRef t_font_name;
	uint2 t_font_size, t_old_style, t_new_style;
	getfontattsnew(t_font_name, t_font_size, t_old_style);

	uint2 fontstyle;
	fontstyle = p_style . style;

	uint32_t t_font_flags;
	t_font_flags = 0;
	t_font_flags |= FF_HAS_TEXTSTYLE;
	setfontattrs(t_font_flags, nil, 0, fontstyle);

	// MW-2012-12-14: [[ Bug ]] If this object is a stack, always recompute fonts
	//   to ensure substacks update properly.
	// MW-2013-03-21: [[ Bug ]] Unless its the templateStack (parent == nil) in which
	//   case we don't want to do any font recomputation.
	if ((gettype() == CT_STACK && parent) || opened)
	{
		if (recomputefonts(parent -> getfontref()))
		{
			recompute();
			t_redraw = true;
		}
	}

	TextPropertyUnmapFont(t_unmap_font);

	// OXT-Beyond: the lines below and through the text are not a matter of the
	//   font, which can be the same one. The name of a graphic or a group was
	//   seen with them only after something else had it drawn again.
	getfontattsnew(t_font_name, t_font_size, t_new_style);
	if (t_new_style != t_old_style)
		t_redraw = true;
	
	if (t_redraw)
		Redraw();
}

void OXTObject::GetEffectiveTextStyle(OXTExecContext& ctxt, OXTInterfaceTextStyle& r_style)
{
	// OXT-Beyond: an object with no textSize of its own gives its owner's
	//   style here, even when it has a style of its own, which is the one it
	//   is drawn with. In a HyperCard stack, where reading the textStyle of
	//   an object with none of its own gives this (GetTextStyle), an object
	//   with a style of its own gives that style. Elsewhere the answer is
	//   kept as it was.
	uint32_t t_own_flag;
	t_own_flag = ctxt . IsHyperTalkCompatible() ? FF_HAS_TEXTSTYLE : FF_HAS_TEXTSIZE;
	if ((m_font_flags & t_own_flag) == 0)
	{
		if (parent)
			parent -> GetEffectiveTextStyle(ctxt, r_style);
		else
			OXTdispatcher -> GetDefaultTextStyle(ctxt, r_style);
	}
	else
	{
		uint2 fontsize, fontstyle;
		OXTNameRef fontname;
		getfontattsnew(fontname, fontsize, fontstyle);
		r_style . style = fontstyle;
	}
}

////////////////////////////////////////////////////////////////////////////////

void OXTObject::GetShowBorder(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_SHOW_BORDER);
}

void OXTObject::SetShowBorder(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_SHOW_BORDER))
		Redraw();
}

void OXTObject::GetShowFocusBorder(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = (extraflags & EF_NO_FOCUS_BORDER) == False;
}

void OXTObject::SetShowFocusBorder(OXTExecContext& ctxt, bool setting)
{
	// Fetch the current transient rect of the control
	uint2 t_old_trans;
	t_old_trans = gettransient();

	if (setting)
		extraflags &= ~EF_NO_FOCUS_BORDER;
	else
		extraflags |= EF_NO_FOCUS_BORDER;

	// Redraw the control if the parent doesn't and we are open
	if (opened)
	{
		// MW-2011-08-18: [[ Layers ]] Take note of transient change and invalidate.
		if (gettype() >= CT_GROUP)
			static_cast<OXTControl *>(this) -> layer_transientchangedandredrawall(t_old_trans);
	}
}

void OXTObject::GetBorderWidth(OXTExecContext& ctxt, uinteger_t& r_width)
{
	r_width = (uinteger_t)borderwidth;
}

void OXTObject::SetBorderWidth(OXTExecContext& ctxt, uinteger_t width)
{
	borderwidth = (uint1)width;
	Redraw();
}

void OXTObject::GetOpaque(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_OPAQUE);
}
void OXTObject::SetOpaque(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_OPAQUE))
		Redraw();
}
void OXTObject::GetShadow(OXTExecContext& ctxt, OXTInterfaceShadow& r_shadow)
{
    r_shadow . is_flag = true;
	r_shadow . flag = getflag(F_SHADOW);
}

void OXTObject::SetShadow(OXTExecContext& ctxt, const OXTInterfaceShadow& p_shadow)
{
	if (p_shadow . is_flag)
	{
		if (changeflag(p_shadow . flag, F_SHADOW))
			Redraw();
	}
	else
	{
		shadowoffset = (int1)p_shadow . shadow;
		flags |= F_SHADOW;
		
		// OXT-Beyond: (as for a shadow of true or false)
		Redraw();
	}	
}

void OXTObject::GetShadowOffset(OXTExecContext& ctxt, integer_t& r_offset)
{
	r_offset = (integer_t)shadowoffset;
}

void OXTObject::SetShadowOffset(OXTExecContext& ctxt, integer_t offset)
{
	shadowoffset = (int1)offset;
	Redraw();
}

void OXTObject::Get3D(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_3D);
}

void OXTObject::Set3D(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_3D))
		Redraw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTObject::SetVisible(OXTExecContext& ctxt, uint32_t part, bool setting)
{
	bool dirty;
	dirty = changeflag(setting, F_VISIBLE);

	// MW-2011-10-17: [[ Bug 9813 ]] Record the current effective rect of the object.
	OXTRectangle t_old_effective_rect;
	if (dirty && opened && gettype() >= CT_GROUP)
		t_old_effective_rect = static_cast<OXTControl *>(this) -> geteffectiverect();
	
    if (dirty)
    {
        signallisteners(P_VISIBLE);
        // AL-2015-09-23: [[ Bug 15197 ]] Hook up widget OnVisibilityChanged.
        visibilitychanged((flags & F_VISIBLE) != 0);
    }
    
    if (dirty && opened)
    {
        // MW-2011-08-18: [[ Layers ]] Take note of the change in visibility.
        if (gettype() >= CT_GROUP)
		{
            static_cast<OXTControl *>(this) -> layer_visibilitychanged(t_old_effective_rect);

			// IM-2016-10-05: [[ Bug 17008 ]] Dirty selection handles when object shown / hidden
			// OXT-Beyond: (also those of an editMode, and of what is in a group)
			static_cast<OXTControl *>(this) -> dirtyhandles();
		}
    }
    
	if (dirty)
        // AL-2015-06-30: [[ Bug 15556 ]] Use refactored function to sync mouse focus
        sync_mfocus(true, true);
}

void OXTObject::GetVisible(OXTExecContext& ctxt, uint32_t part, bool& r_setting)
{
	r_setting = isvisible(false);
}

void OXTObject::GetEffectiveVisible(OXTExecContext& ctxt, uint32_t part, bool& r_setting)
{
	r_setting = isvisible(true);
}

void OXTObject::GetInvisible(OXTExecContext& ctxt, uint32_t part, bool& r_setting)
{
	r_setting = !isvisible(false);
}

void OXTObject::SetInvisible(OXTExecContext& ctxt, uint32_t part, bool setting)
{
	SetVisible(ctxt, part, !setting);
}

void OXTObject::GetEffectiveInvisible(OXTExecContext& ctxt, uint32_t part, bool& r_setting)
{
    r_setting = !isvisible(true);
}

void OXTObject::GetEnabled(OXTExecContext& ctxt, uint32_t part, bool& r_setting)
{
	r_setting = (flags & F_DISABLED) == False;
}

void OXTObject::SetEnabled(OXTExecContext& ctxt, uint32_t part, bool setting)
{
    SetDisabled(ctxt, part, !setting);
}

void OXTObject::GetDisabled(OXTExecContext& ctxt, uint32_t part, bool& r_setting)
{
	r_setting = getflag(F_DISABLED);
}

void OXTObject::SetDisabled(OXTExecContext& ctxt, uint32_t part, bool setting)
{
	bool t_dirty;
	t_dirty = changeflag(setting, F_DISABLED);
		
	if (flags & F_DISABLED && state & CS_KFOCUSED)
	{
		OXTCard *t_card = getcard(part);
		if (t_card == nil)
			t_card = getcard();
		t_card->kunfocus();
	}

	if (t_dirty)
		Redraw();
}

void OXTObject::GetSelected(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getstate(CS_SELECTED);
}

void OXTObject::SetSelected(OXTExecContext& ctxt, bool setting)
{
	if (setting != ((state & CS_SELECTED) != 0))
	{
		if (setting)
			OXTSelectedObjectsAdd(this);
		else
			OXTSelectedObjectsRemove(this);
	}
}

void OXTObject::GetTraversalOn(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_TRAVERSAL_ON);
}

void OXTObject::SetTraversalOn(OXTExecContext& ctxt, bool setting)
{
	bool t_dirty;
	t_dirty = changeflag(setting, F_TRAVERSAL_ON);
		
	if (state & CS_KFOCUSED && !(flags & F_TRAVERSAL_ON))
		state &= ~CS_KFOCUSED;

	if (t_dirty)
		Redraw();
}

////////////////////////////////////////////////////////////////////////////////

void OXTObject::GetOwner(OXTExecContext& ctxt, OXTStringRef& r_owner)
{
	if (parent)
		parent -> GetName(ctxt, r_owner);
}

void OXTObject::GetShortOwner(OXTExecContext& ctxt, OXTStringRef& r_owner)
{
	if (parent)
		parent -> GetShortName(ctxt, r_owner);
}

void OXTObject::GetAbbrevOwner(OXTExecContext& ctxt, OXTStringRef& r_owner)
{
	if (parent)
		parent -> GetAbbrevName(ctxt, r_owner);
}

void OXTObject::GetLongOwner(OXTExecContext& ctxt, uint32_t p_part_id, OXTStringRef& r_owner)
{
	if (parent)
        parent -> GetLongName(ctxt, p_part_id, r_owner);
}

void OXTObject::DoGetProperties(OXTExecContext& ctxt, uint32_t part, bool p_effective, OXTArrayRef& r_props)
{
	const PropList *table;
	uint2 tablesize;

	switch (gettype())
	{
	case CT_STACK:
		table = stackprops;
		tablesize = ELEMENTS(stackprops);
		break;
	case CT_CARD:
		table = cardprops;
		tablesize = ELEMENTS(cardprops);
		break;
	case CT_GROUP:
		table = groupprops;
		tablesize = ELEMENTS(groupprops);
		break;
	case CT_BUTTON:
		table = buttonprops;
		tablesize = ELEMENTS(buttonprops);
		break;
	case CT_FIELD:
		table = fieldprops;
		tablesize = ELEMENTS(fieldprops);
		break;
	case CT_IMAGE:
		table = imageprops;
		tablesize = ELEMENTS(imageprops);
		break;
	case CT_GRAPHIC:
		table = graphicprops;
		tablesize = ELEMENTS(graphicprops);
		break;
	case CT_SCROLLBAR:
		table = scrollbarprops;
		tablesize = ELEMENTS(scrollbarprops);
		break;
	case CT_PLAYER:
		table = playerprops;
		tablesize = ELEMENTS(playerprops);
		break;
	case CT_EPS:
		table = epsprops;
		tablesize = ELEMENTS(epsprops);
		break;
	case CT_COLOR_PALETTE:
		table = colorpaletteprops;
		tablesize = ELEMENTS(colorpaletteprops);
		break;
	case CT_AUDIO_CLIP:
		table = audioclipprops;
		tablesize = ELEMENTS(audioclipprops);
		break;
	case CT_VIDEO_CLIP:
		table = videoclipprops;
		tablesize = ELEMENTS(videoclipprops);
		break;
    case CT_WIDGET:
        table = widgetprops;
        tablesize = ELEMENTS(widgetprops);
        break;
	default:
		return;
	}
	bool t_success;
	t_success = true;

	OXTAutoArrayRef t_array;
	if (t_success)
		t_success = OXTArrayCreateMutable(&t_array);
	if (t_success)
    {
		{
			OXTErrorsLocked t_locked;
			while (tablesize--)
            {
                OXTAutoValueRef t_value;
                const char* t_token = table[tablesize].token;

                // MERG-2013-06-24: [[ RevisedPropsProp ]] Treat the short name specially to ensure
                //   round-tripping. If the name is empty, then return empty for 'name'.
                if ((Properties)table[tablesize].value == P_SHORT_NAME)
                {
                    if (isunnamed())
                        t_value = OXTValueRetain(kOXTEmptyString);
                    else
                        getstringprop(ctxt, part, P_SHORT_NAME, p_effective, (OXTStringRef&)&t_value);
                }
                else
                    getvariantprop(ctxt, part, (Properties)table[tablesize].value, p_effective, &t_value);

                // A property in the table above that this kind of object does
                // not answer (an EPS has no property table of its own, so its
                // postScript, pageCount and the rest are not found; a video
                // clip has no playLoudness) makes getprop return false WITHOUT
                // throwing, leaving t_value nil. Storing nil crashed the
                // engine on "the properties of the templateEPS" and of the
                // templateVideoClip (and of any EPS or video clip), issue 518,
                // in LiveCode Community 9.6.3 too. Such a key is left out:
                // there is no value to give, and leaving it out keeps
                // "set the properties" of the same object able to take the
                // array back. Every object whose properties were answered
                // before gets exactly the array it got before.
                if (!ctxt . HasError() && *t_value != nil)
                    OXTOrTellScript(OXTArrayStoreValue(*t_array, false, OXTNAME(t_token), *t_value));
			}
		}
		t_success = OXTArrayCopy(*t_array, r_props);
	}
	
	if (t_success)
		return;

	ctxt . Throw();
}

void OXTObject::GetProperties(OXTExecContext& ctxt, uint32_t part, OXTArrayRef& r_props)
{
    DoGetProperties(ctxt, part, false, r_props);
}

// MERG-2013-05-07: [[ RevisedPropsProp ]] Array of object props that must be set first
//   to ensure other properties don't set them differently.
static struct { Properties prop; const char *tag; } s_preprocess_props[] =
{
    // MERG-2013-08-30: [[ RevisedPropsProp ]] Ensure lockLocation of groups is set before rectangle
    { P_LOCK_LOCATION, "lockLocation" },
    { P_LOCK_LOCATION, "lockLoc" },
    { P_RECTANGLE, "rectangle" },// gradients will be wrong if this isn't set first
    { P_RECTANGLE, "rect" },     // synonym
    { P_WIDTH, "width" },        // incase left,right are in the array
    { P_HEIGHT, "height" },      // incase top,bottom are in the array
    { P_STYLE, "style" },        // changes numerous properties including text alignment
    { P_TEXT_SIZE, "textSize" }, // changes textHeight
	// MERG-2013-06-24: [[ RevisedPropsProp ]] Ensure filename takes precedence over text.
    { P_FILE_NAME, "fileName" }, // setting image filenames to empty after setting the text will clear them
    // MERG-2013-07-20: [[ Bug 11060 ]] hilitedLines being lost.
    { P_LIST_BEHAVIOR, "listBehavior" }, // setting hilitedLines before listBehavior will lose the hilited lines
    { P_HTML_TEXT, "htmlText" }, // setting hilitedLines before htmlText will lose the hilited lines
    // MERG-2013-08-30: [[ RevisedPropsProp ]] Ensure button text has precedence over label and menuHistory
    { P_TEXT, "text" },
    { P_MENU_HISTORY, "menuHistory" },
    { P_FORE_PATTERN, "forePattern" },
    { P_FORE_PATTERN, "foregroundPattern" },
    { P_FORE_PATTERN, "textPattern" },
    { P_FORE_PATTERN, "thumbPattern" },
    { P_BACK_PATTERN, "backPattern" },
    { P_BACK_PATTERN, "backgroundPattern" },
    { P_BACK_PATTERN, "fillPat" },
    { P_HILITE_PATTERN, "hilitePattern" },
    { P_HILITE_PATTERN, "markerPattern" },
    { P_HILITE_PATTERN, "thirdPattern" },
    { P_BORDER_PATTERN, "borderPattern" },
    { P_TOP_PATTERN, "topPattern" },
    { P_BOTTOM_PATTERN, "bottomPattern" },
    { P_SHADOW_PATTERN, "shadowPattern" },
    { P_FOCUS_PATTERN, "focusPattern" },
    { P_PATTERNS, "patterns" },
};

void OXTObject::SetProperties(OXTExecContext& ctxt, uint32_t part, OXTArrayRef p_props)
{
	// MW-2011-08-18: [[ Redraw ]] Update to use redraw.
	OXTRedrawLockScreen();
	{
		OXTErrorsLocked t_locked;
		OXTValueRef t_value;
        OXTExecValue t_exec_value;
        uindex_t j;
        // MERG-2013-05-07: [[ RevisedPropsProp ]] pre-process to ensure properties
		//   that impact others are set first.
        // (A handler of a message about one of them may delete the object)
        uindex_t t_preprocess_size = sizeof(s_preprocess_props) / sizeof(s_preprocess_props[0]);
        for (j=0; j<t_preprocess_size && !isdeleted(); j++)
        {
			// MERG-2013-06-24: [[ RevisedPropsProp ]] Make sure we do a case-insensitive search
			//   for the property name.
            if (!OXTArrayFetchValue(p_props, false, OXTNAME(s_preprocess_props[j].tag), t_value))
                continue;

            // MW-2013-06-24: [[ RevisedPropsProp ]] Workaround Bug 10977 - only set the
            //   'filename' of an image if it is non-empty or the image has a filename.
            if (s_preprocess_props[j].prop == P_FILE_NAME && gettype() == CT_IMAGE &&
                OXTValueIsEmpty(t_value) && !getflag(F_HAS_FILENAME))
                continue;

            t_exec_value . valueref_value = OXTValueRetain(t_value);
            t_exec_value . type = kOXTExecValueTypeValueRef;
            setprop(ctxt, part, (Properties)s_preprocess_props[j].prop, nil, False, t_exec_value);

            ctxt . IgnoreLastError();
        }

		uintptr_t t_iterator;
		t_iterator = 0;
        OXTNameRef t_key;
		while(!isdeleted() && OXTArrayIterate(p_props, t_iterator, t_key, t_value))
		{
			OXTScriptPoint sp(OXTNameGetString(t_key));
			Symbol_type type;
			const LT *te;
			if (sp.next(type) && sp.lookup(SP_FACTOR, te) == PS_NORMAL
			        && te->type == TT_PROPERTY && te->which != P_ID)
			{
                // MERG-2013-05-07: [[ RevisedPropsProp ]] check if the key was
                //   in the pre-processed.
                // MW-2013-06-24: [[ RevisedPropsProp ]] set a boolean if the prop has already been
                //   set.
                bool t_been_preprocessed;
                t_been_preprocessed = false;
                for (j=0; j<t_preprocess_size; j++)
                    if (te->which == s_preprocess_props[j].prop)
                    {
                        t_been_preprocessed = true;
                        break;
                    }

                // MW-2013-06-24: [[ RevisedPropsProp ]] Only attempt to set the prop if it hasn't
                //   already been processed.
                if (t_been_preprocessed)
                    continue;

                // MW-2013-06-24: [[ RevisedPropsProp ]] Workaround Bug 10977 - only set the
                //   'filename' of an image if it is non-empty or the image has a filename.
                if (te->which == P_FILE_NAME && gettype() == CT_IMAGE &&
                    OXTValueIsEmpty(t_value) && !getflag(F_HAS_FILENAME))
                    continue;

                t_exec_value . valueref_value = OXTValueRetain(t_value);
                t_exec_value . type = kOXTExecValueTypeValueRef;
                setprop(ctxt, part, (Properties)te->which, nil, False, t_exec_value);

                ctxt . IgnoreLastError();
			}
		}
	}
	OXTRedrawUnlockScreen();
}

void OXTObject::GetEffectiveProperties(OXTExecContext& ctxt, uint32_t part, OXTArrayRef& r_props)
{
    DoGetProperties(ctxt, part, true, r_props);
}

void OXTObject::GetCustomPropertySet(OXTExecContext& ctxt, OXTStringRef& r_propset)
{
	r_propset = (OXTStringRef)OXTValueRetain(OXTNameGetString(getdefaultpropsetname()));
}

void OXTObject::SetCustomPropertySet(OXTExecContext& ctxt, OXTStringRef propset)
{
	OXTNewAutoNameRef t_propset_name;
	if (OXTNameCreate(propset, &t_propset_name))
	{
		if (props == nil)
			if (!OXTObjectPropertySet::createwithname(kOXTEmptyName, props))
				return;

		if (props -> hasname(*t_propset_name))
			return;

		OXTObjectPropertySet *t_set;
		t_set = props;
		while(t_set -> getnext() != nil && !t_set -> getnext() -> hasname(*t_propset_name))
			t_set = t_set -> getnext();

		if (t_set -> getnext() == nil)
		{
			if (!OXTObjectPropertySet::createwithname(*t_propset_name, t_set))
				return;

			t_set -> setnext(props);
			props = t_set;
		}
		else
		{
			OXTObjectPropertySet *t_next_set;
			t_next_set = t_set -> getnext();
			t_set -> setnext(t_next_set -> getnext());
			t_next_set -> setnext(props);
			props = t_next_set;
		}
		return;
	}

	ctxt . Throw();
}

void OXTObject::GetCustomPropertySets(OXTExecContext& ctxt, uindex_t& r_count, OXTStringRef*& r_propsets)
{
	bool t_success;
	t_success = true;

	OXTAutoListRef t_propsets;
	OXTObjectPropertySet *p = props;
	
	OXTAutoArray<OXTStringRef> t_list;

	while (t_success && p != NULL)
	{
		if (!p -> hasname(kOXTEmptyName))
			t_success = t_list . Push(OXTValueRetain(OXTNameGetString(p -> getname())));
		p = p -> getnext();
	}

	if (t_success)
	{
		t_list . Take(r_propsets, r_count);
		return;
	}
	
	ctxt . Throw();
}

void OXTObject::SetCustomPropertySets(OXTExecContext& ctxt, uindex_t p_count, OXTStringRef* p_propsets)
{
	// What needs memory comes first: a new set for each name, and the one without a name. So
	// either the list becomes what the script says, or it stays as it is. (When there was no
	// memory for a name halfway, the sets of the names after it were gone with what they held.)
	OXTObjectPropertySet *newprops = nil, *newp = nil, *t_default = nil;
	bool t_success;
	t_success = true;
	for (uindex_t i = 0; i < p_count && t_success; i++)
	{
		OXTNewAutoNameRef t_name;
		OXTObjectPropertySet *t_set = nil;
		t_success = OXTMemoryHasRoom() &&
				OXTNameCreate(p_propsets[i], &t_name) &&
				OXTObjectPropertySet::createwithname(*t_name, t_set);
		if (!t_success)
			break;
		if (newprops == nil)
			newprops = t_set;
		else
			newp->setnext(t_set);
		newp = t_set;
	}
	if (t_success && newprops != nil)
		t_success = OXTObjectPropertySet::createwithname(kOXTEmptyName, t_default);
	if (!t_success)
	{
		deletepropsets(newprops);
		ctxt . Throw();
		return;
	}

	// The sets that are there already take the places of the new ones of their names. What isn't
	// in the list then goes at the end.
	OXTObjectPropertySet *t_unused = nil;
	OXTObjectPropertySet *t_before = nil;
	for (OXTObjectPropertySet *t_new = newprops; t_new != nil; t_new = t_before->getnext())
	{
		OXTObjectPropertySet *lp = nil;
		OXTObjectPropertySet *p = props;
		while (p != nil && !p->hasname(t_new->getname()))
		{
			lp = p;
			p = p->getnext();
		}
		if (p != nil)
		{
			if (p == props)
				props = props->getnext();
			else
				lp->setnext(p->getnext());
			p->setnext(t_new->getnext());
			if (t_before == nil)
				newprops = p;
			else
				t_before->setnext(p);
			t_new->setnext(t_unused);
			t_unused = t_new;
			t_new = p;
		}
		t_before = t_new;
	}

	while (props != nil)
	{
		OXTObjectPropertySet *sp = props->getnext();
		if (props->hasname(kOXTEmptyName))
		{
			if (t_default != nil)
			{
				t_default->setnext(t_unused);
				t_unused = t_default;
				t_default = nil;
			}
			props->setnext(newprops);
			newprops = props;
		}
		else
		{
			props->setnext(t_unused);
			t_unused = props;
		}
		props = sp;
	}
	if (t_default != nil)
	{
		t_default->setnext(newprops);
		newprops = t_default;
	}
	props = newprops;
	deletepropsets(t_unused);
}

////////////////////////////////////////////////////////////////////////////////

void OXTObject::GetInk(OXTExecContext& ctxt, intenum_t& r_ink)
{
	r_ink = (intenum_t)ink;
}

void OXTObject::SetInk(OXTExecContext& ctxt, intenum_t newink)
{
	if (ink != (uint1)newink)
	{
		ink = (uint1)newink;
		Redraw();
	}
}

void OXTObject::GetCantSelect(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = !(isselectable(true));
}

void OXTObject::SetCantSelect(OXTExecContext& ctxt, bool setting)
{
	if (setting)
		extraflags |= EF_CANT_SELECT;
	else
		extraflags &= ~EF_CANT_SELECT;
	Redraw();
}

void OXTObject::GetEffectiveCantSelect(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = !(isselectable(false));
}

void OXTObject::GetBlendLevel(OXTExecContext& ctxt, uinteger_t& r_level)
{
	r_level = (uinteger_t)(100 - blendlevel);
}

void OXTObject::SetBlendLevel(OXTExecContext& ctxt, uinteger_t level)
{
	level = level > 100 ? 0 : 100 - level;
	if ((uint1)level != blendlevel)
	{
		blendlevel = (uint1)level;

		// MW-2012-04-11: [[ Bug ]] Special case for when a dynamic layer has its
		//   blend level changed - all we need do is invalidate the card.
		if (gettype() < CT_GROUP || !static_cast<OXTControl *>(this) -> layer_issprite())
			Redraw();
		else
			getcard() -> layer_dirtyrect(static_cast<OXTControl *>(this) -> geteffectiverect());
	}
}

void OXTObject::SetRectProp(OXTExecContext& ctxt, bool p_effective, OXTRectangle p_rect)
{
	OXTRectangle t_rect;
	t_rect = p_rect;
	// MW-2012-10-26: Adjust the rectangle appropriately based on any effective margins.
	if (p_effective)
	{
		OXTRectangle t_outer_rect;
		t_outer_rect = getrectangle(true);

		OXTRectangle t_inner_rect;
		t_inner_rect = getrectangle(false);

		t_rect . x += t_inner_rect . x - t_outer_rect . x;
		t_rect . y += t_inner_rect . y - t_outer_rect . y;
		t_rect . width -= (t_inner_rect . x - t_outer_rect . x) + (t_outer_rect . x + t_outer_rect . width - (t_inner_rect . x + t_inner_rect . width));
		t_rect . height -= (t_inner_rect . y - t_outer_rect . y) + (t_outer_rect . y + t_outer_rect . height - (t_inner_rect . y + t_inner_rect . height));
	}

	if (!OXTU_equal_rect(t_rect, rect))
	{
		bool t_sync_mouse = false;
		if (OXTU_point_in_rect(rect, OXTInputGetMouseX(), OXTInputGetMouseY()))
		{
			if (!OXTU_point_in_rect(t_rect, OXTInputGetMouseX(), OXTInputGetMouseY()))
				t_sync_mouse = true;
		}
		else
		{
			if (OXTU_point_in_rect(t_rect, OXTInputGetMouseX(), OXTInputGetMouseY()))
				t_sync_mouse = true;
		}

		if (gettype() >= CT_GROUP)
		{
			// MW-2011-08-18: [[ Layers ]] Notify of change of rect.
			static_cast<OXTControl *>(this) -> layer_setrect(t_rect, false);
			// Notify the parent of the resize.
			resizeparent();
		}
		else
			setrect(t_rect);

		if (t_sync_mouse)
			sync_mfocus(false, false);
	}
}

void OXTObject::GetRectPoint(OXTExecContext& ctxt, bool effective, Properties which, OXTPoint &r_point)
{
	OXTRectangle t_rect;
	t_rect = getrectangle(effective);

	switch (which)
	{
	case P_LOCATION:
		r_point . x = t_rect . x + (t_rect . width >> 1);
		r_point . y = t_rect . y + (t_rect . height >> 1);
		break;
	case P_TOP_LEFT:
		r_point . x = t_rect . x;
		r_point . y = t_rect . y;
		break;
	case P_TOP_RIGHT:
		r_point . x = t_rect . x + t_rect . width;
		r_point . y = t_rect . y;
		break;
	case P_BOTTOM_LEFT:
		r_point . x = t_rect . x;
		r_point . y = t_rect . y + t_rect . height;
		break;
	case P_BOTTOM_RIGHT:
		r_point . x = t_rect . x + t_rect . width;
		r_point . y = t_rect . y + t_rect . height;
		break;
	default:
		break;
	}
}

void OXTObject::SetRectPoint(OXTExecContext& ctxt, bool effective, Properties which, OXTPoint point)
{
	OXTRectangle t_rect;
	t_rect = getrectangle(effective);

	switch (which)
	{
	case P_LOCATION:
		point . x -= t_rect . width >> 1;
		point . y -= t_rect . height >> 1;
		break;
	case P_BOTTOM_LEFT:
		point . y -= t_rect . height;
		break;
	case P_BOTTOM_RIGHT:
		point . x -= t_rect . width;
		point . y -= t_rect . height;
		break;
	case P_TOP_LEFT:
		break;
	case P_TOP_RIGHT:
		point . x -= t_rect . width;
		break;
	default:
		OXTUnreachable();
		break;
	}

	t_rect . x = point . x;
	t_rect . y = point . y;

	SetRectProp(ctxt, effective, t_rect);
}

void OXTObject::GetRectValue(OXTExecContext& ctxt, bool effective, Properties which, integer_t& r_value)
{
	OXTRectangle t_rect;
	t_rect = getrectangle(effective);

	switch (which)
	{
	case P_LEFT:
		r_value = t_rect . x;
		break;
	case P_TOP:
		r_value = t_rect . y;
		break;
	case P_RIGHT:
		r_value = t_rect . x + t_rect . width;
		break;
	case P_BOTTOM:
		r_value = t_rect . y + t_rect . height;
		break;
	case P_WIDTH:
		r_value = t_rect . width;
		break;
	case P_HEIGHT:
		r_value = t_rect . height;
		break;
	default:
		break;
	}
}

void OXTObject::SetRectValue(OXTExecContext& ctxt, bool effective, Properties which, integer_t value)
{
	OXTRectangle t_rect;
	t_rect = getrectangle(effective);

	switch (which)
	{
	case P_LEFT:
		t_rect . x = value;
		break;
	case P_RIGHT:
		t_rect . x = value - t_rect . width;
		break;
	case P_TOP:
		t_rect . y = value;
		break;
	case P_BOTTOM:
		t_rect . y = value - t_rect . height;
		break;
	case P_WIDTH:
		if (!getflag(F_LOCK_LOCATION))
			t_rect . x += (t_rect . width - value) >> 1;
		t_rect . width = OXTU_max(value, 1);
		break;
	case P_HEIGHT:
		if (!getflag(F_LOCK_LOCATION))
			t_rect . y += (t_rect . height - value) >> 1;
		t_rect . height = OXTU_max(value, 1);
		break;
	default:
		OXTUnreachable();
		break;
	}

	SetRectProp(ctxt, effective, t_rect);
}

void OXTObject::GetLocation(OXTExecContext& ctxt, OXTPoint& r_location)
{
	GetRectPoint(ctxt, false, P_LOCATION, r_location);
}

void OXTObject::SetLocation(OXTExecContext& ctxt, OXTPoint location)
{
	SetRectPoint(ctxt, false, P_LOCATION, location);
}

void OXTObject::GetEffectiveLocation(OXTExecContext& ctxt, OXTPoint& r_location)
{
	GetRectPoint(ctxt, true, P_LOCATION, r_location);
}

void OXTObject::SetEffectiveLocation(OXTExecContext& ctxt, OXTPoint location)
{
	SetRectPoint(ctxt, true, P_LOCATION, location);
}

void OXTObject::GetLeft(OXTExecContext& ctxt, integer_t& r_value)
{
	GetRectValue(ctxt, false, P_LEFT, r_value);
}

void OXTObject::SetLeft(OXTExecContext& ctxt, integer_t value)
{
	SetRectValue(ctxt, false, P_LEFT, value);
}

void OXTObject::GetEffectiveLeft(OXTExecContext& ctxt, integer_t& r_value)
{
	GetRectValue(ctxt, true, P_LEFT, r_value);
}

void OXTObject::SetEffectiveLeft(OXTExecContext& ctxt, integer_t value)
{
	SetRectValue(ctxt, true, P_LEFT, value);
}

void OXTObject::GetTop(OXTExecContext& ctxt, integer_t& r_value)
{
	GetRectValue(ctxt, false, P_TOP, r_value);
}
void OXTObject::SetTop(OXTExecContext& ctxt, integer_t value)
{
	SetRectValue(ctxt, false, P_TOP, value);
}

void OXTObject::GetEffectiveTop(OXTExecContext& ctxt, integer_t& r_value)
{
	GetRectValue(ctxt, true, P_TOP, r_value);
}

void OXTObject::SetEffectiveTop(OXTExecContext& ctxt, integer_t value)
{
	SetRectValue(ctxt, true, P_TOP, value);
}

void OXTObject::GetRight(OXTExecContext& ctxt, integer_t& r_value)
{
	GetRectValue(ctxt, false, P_RIGHT, r_value);
}
void OXTObject::SetRight(OXTExecContext& ctxt, integer_t value)
{
	SetRectValue(ctxt, false, P_RIGHT, value);
}

void OXTObject::GetEffectiveRight(OXTExecContext& ctxt, integer_t& r_value)
{
	GetRectValue(ctxt, true, P_RIGHT, r_value);
}

void OXTObject::SetEffectiveRight(OXTExecContext& ctxt, integer_t value)
{
	SetRectValue(ctxt, true, P_RIGHT, value);
}

void OXTObject::GetBottom(OXTExecContext& ctxt, integer_t& r_value)
{
	GetRectValue(ctxt, false, P_BOTTOM, r_value);
}
void OXTObject::SetBottom(OXTExecContext& ctxt, integer_t value)
{
	SetRectValue(ctxt, false, P_BOTTOM, value);
}

void OXTObject::GetEffectiveBottom(OXTExecContext& ctxt, integer_t& r_value)
{
	GetRectValue(ctxt, true, P_BOTTOM, r_value);
}

void OXTObject::SetEffectiveBottom(OXTExecContext& ctxt, integer_t value)
{
	SetRectValue(ctxt, true, P_BOTTOM, value);
}

void OXTObject::GetWidth(OXTExecContext& ctxt, uinteger_t& r_value)
{
	integer_t t_value;
	GetRectValue(ctxt, false, P_WIDTH, t_value);
	r_value = (uinteger_t)t_value;
}
void OXTObject::SetWidth(OXTExecContext& ctxt, uinteger_t value)
{
	SetRectValue(ctxt, false, P_WIDTH, value);
}

void OXTObject::GetEffectiveWidth(OXTExecContext& ctxt, uinteger_t& r_value)
{
	integer_t t_value;
	GetRectValue(ctxt, true, P_WIDTH, t_value);
	r_value = (uinteger_t)t_value;
}

void OXTObject::SetEffectiveWidth(OXTExecContext& ctxt, uinteger_t value)
{
	SetRectValue(ctxt, true, P_WIDTH, value);
}

void OXTObject::GetHeight(OXTExecContext& ctxt, uinteger_t& r_value)
{
	integer_t t_value;
	GetRectValue(ctxt, false, P_HEIGHT, t_value);
	r_value = (uinteger_t)t_value;
}
void OXTObject::SetHeight(OXTExecContext& ctxt, uinteger_t value)
{
	SetRectValue(ctxt, false, P_HEIGHT, value);
}

void OXTObject::GetEffectiveHeight(OXTExecContext& ctxt, uinteger_t& r_value)
{
	integer_t t_value;
	GetRectValue(ctxt, true, P_HEIGHT, t_value);
	r_value = (uinteger_t)t_value;
}

void OXTObject::SetEffectiveHeight(OXTExecContext& ctxt, uinteger_t value)
{
	SetRectValue(ctxt, true, P_HEIGHT, value);
}

void OXTObject::GetTopLeft(OXTExecContext& ctxt, OXTPoint& r_location)
{
	GetRectPoint(ctxt, false, P_TOP_LEFT, r_location);
}

void OXTObject::SetTopLeft(OXTExecContext& ctxt, OXTPoint location)
{
	SetRectPoint(ctxt, false, P_TOP_LEFT, location);
}

void OXTObject::GetEffectiveTopLeft(OXTExecContext& ctxt, OXTPoint& r_location)
{
	GetRectPoint(ctxt, true, P_TOP_LEFT, r_location);
}

void OXTObject::SetEffectiveTopLeft(OXTExecContext& ctxt, OXTPoint location)
{
	SetRectPoint(ctxt, true, P_TOP_LEFT, location);
}

void OXTObject::GetTopRight(OXTExecContext& ctxt, OXTPoint& r_location)
{
	GetRectPoint(ctxt, false, P_TOP_RIGHT, r_location);
}

void OXTObject::SetTopRight(OXTExecContext& ctxt, OXTPoint location)
{
	SetRectPoint(ctxt, false, P_TOP_RIGHT, location);
}

void OXTObject::GetEffectiveTopRight(OXTExecContext& ctxt, OXTPoint& r_location)
{
	GetRectPoint(ctxt, true, P_TOP_RIGHT, r_location);
}

void OXTObject::SetEffectiveTopRight(OXTExecContext& ctxt, OXTPoint location)
{
	SetRectPoint(ctxt, true, P_TOP_RIGHT, location);
}

void OXTObject::GetBottomLeft(OXTExecContext& ctxt, OXTPoint& r_location)
{
	GetRectPoint(ctxt, false, P_BOTTOM_LEFT, r_location);
}

void OXTObject::SetBottomLeft(OXTExecContext& ctxt, OXTPoint location)
{
	SetRectPoint(ctxt, false, P_BOTTOM_LEFT, location);
}

void OXTObject::GetEffectiveBottomLeft(OXTExecContext& ctxt, OXTPoint& r_location)
{
	GetRectPoint(ctxt, true, P_BOTTOM_LEFT, r_location);
}

void OXTObject::SetEffectiveBottomLeft(OXTExecContext& ctxt, OXTPoint location)
{
	SetRectPoint(ctxt, true, P_BOTTOM_LEFT, location);
}

void OXTObject::GetBottomRight(OXTExecContext& ctxt, OXTPoint& r_location)
{
	GetRectPoint(ctxt, false, P_BOTTOM_RIGHT, r_location);
}

void OXTObject::SetBottomRight(OXTExecContext& ctxt, OXTPoint location)
{
	SetRectPoint(ctxt, false, P_BOTTOM_RIGHT, location);
}

void OXTObject::GetEffectiveBottomRight(OXTExecContext& ctxt, OXTPoint& r_location)
{
	GetRectPoint(ctxt, true, P_BOTTOM_RIGHT, r_location);
}

void OXTObject::SetEffectiveBottomRight(OXTExecContext& ctxt, OXTPoint location)
{
	SetRectPoint(ctxt, true, P_BOTTOM_RIGHT, location);
}

void OXTObject::GetRectangle(OXTExecContext& ctxt, OXTRectangle& r_rect)
{
	r_rect = getrectangle(false);
}

void OXTObject::SetRectangle(OXTExecContext& ctxt, OXTRectangle p_rect)
{
	SetRectProp(ctxt, false, p_rect);
}

void OXTObject::GetEffectiveRectangle(OXTExecContext& ctxt, OXTRectangle& r_rect)
{
	r_rect = getrectangle(true);
}

void OXTObject::SetEffectiveRectangle(OXTExecContext& ctxt, OXTRectangle p_rect)
{
	SetRectProp(ctxt, true, p_rect);
}

////////////////////////////////////////////////////////////////////////////////

void OXTObject::GetEncoding(OXTExecContext& ctxt, intenum_t& r_encoding)
{
	r_encoding = hasunicode() ? 1 : 0;
}

////////////////////////////////////////////////////////////////////////////////

void OXTObject::GetTextStyleElement(OXTExecContext& ctxt, OXTNameRef p_index, bool& r_setting)
{
    uint2 t_style_set;
    if ((m_font_flags & FF_HAS_TEXTSTYLE) == 0)
        t_style_set = FA_DEFAULT_STYLE;
    else
        t_style_set = gettextstyle();
    
    Font_textstyle t_style;
    if (OXTF_parsetextstyle(OXTNameGetString(p_index), t_style) == ES_NORMAL)
    {
        r_setting = OXTF_istextstyleset(t_style_set, t_style);
        return;
    }
    
    ctxt . Throw();
}

void OXTObject::SetTextStyleElement(OXTExecContext& ctxt, OXTNameRef p_index, bool p_setting)
{
    Font_textstyle t_style;
    if (OXTF_parsetextstyle(OXTNameGetString(p_index), t_style) == ES_NORMAL)
    {
        uint2 t_style_set;
		if ((m_font_flags & FF_HAS_TEXTSTYLE) == 0)
			t_style_set = FA_DEFAULT_STYLE;
		else
			t_style_set = gettextstyle();
        
        OXTF_changetextstyle(t_style_set, t_style, p_setting);
        
        OXTInterfaceTextStyle t_interface_style;
        t_interface_style . style = t_style_set;
        SetTextStyle(ctxt, t_interface_style);
        return;
    }
    
    ctxt . Throw();
}

void OXTObject::GetCustomKeysElement(OXTExecContext& ctxt, OXTNameRef p_index, OXTStringRef& r_string)
{
    OXTObjectPropertySet *t_propset;
    if (findpropset(p_index, true, t_propset))
    {
        if (t_propset -> list(r_string))
            return;
    }
    else
    {
        r_string = OXTValueRetain(kOXTEmptyString);
        return;
    }
    
    ctxt . Throw();
}

void OXTObject::GetCustomProperties(OXTExecContext& ctxt, OXTValueRef& r_array)
{
    GetCustomPropertiesElement(ctxt, kOXTEmptyName, r_array);
}

void OXTObject::GetCustomPropertiesElement(OXTExecContext& ctxt, OXTNameRef p_index, OXTValueRef& r_array)
{
    OXTObjectPropertySet *t_propset;
    if (findpropset(p_index, true, t_propset))
    {
        OXTAutoArrayRef t_array;
        if (t_propset -> fetch(&t_array))
        {
            r_array = OXTValueRetain(*t_array);
            return;
        }
    }
    else
    {
        r_array = OXTValueRetain(kOXTEmptyString);
        return;
    }
    
    ctxt . Throw();
}

void OXTObject::SetCustomKeysElement(OXTExecContext& ctxt, OXTNameRef p_index, OXTStringRef p_string)
{
    OXTObjectPropertySet *t_propset;
    if (OXTStringIsEmpty(p_string))
    {
        if (findpropset(p_index, true, t_propset))
            t_propset -> clear();
        return;
    }

    if (!ensurepropset(p_index, true, t_propset) || !t_propset -> restrict(p_string))
        ctxt . Throw();
}

void OXTObject::SetCustomProperties(OXTExecContext& ctxt, OXTValueRef p_array)
{
    SetCustomPropertiesElement(ctxt, kOXTEmptyName, p_array);
}

void OXTObject::SetCustomPropertiesElement(OXTExecContext& ctxt, OXTNameRef p_index, OXTValueRef p_array)
{
    OXTObjectPropertySet *t_propset;
    if  (!OXTValueIsArray(p_array))
    {
        if (findpropset(p_index, true, t_propset))
            t_propset -> clear();
        return;
    }
    
    if (!ensurepropset(p_index, true, t_propset) || !t_propset -> store((OXTArrayRef)p_array))
        ctxt . Throw();
}

void OXTObject::GetCustomKeys(OXTExecContext& ctxt, OXTStringRef& r_string)
{
    GetCustomKeysElement(ctxt, kOXTEmptyName, r_string);
}

void OXTObject::SetCustomKeys(OXTExecContext& ctxt, OXTStringRef p_string)
{
    SetCustomKeysElement(ctxt, kOXTEmptyName, p_string);
}

void OXTObject::GetCardIds(OXTExecContext& ctxt, OXTCard *p_cards, bool p_all, uint32_t p_id, uindex_t& r_count, uinteger_t*& r_ids)
{
	OXTAutoArray<uinteger_t> t_ids;
    bool t_success;
    
    t_success = true;
    if (p_cards != nil)
	{
		OXTCard *cptr = p_cards;
		do
		{
            if (p_all || cptr -> countme(p_id, False))
            {
                uint32_t t_id;
                t_id = cptr -> getid();
                t_success = t_ids . Push(t_id);
            }
            cptr = cptr -> next();
		}
		while (cptr != p_cards && t_success);
	}
    
    t_ids . Take(r_ids, r_count);
}

void OXTObject::GetCardNames(OXTExecContext& ctxt, OXTCard *p_cards, bool p_all, uint32_t p_id, uindex_t& r_count, OXTStringRef*& r_names)
{
	OXTAutoArray<OXTStringRef> t_names;
    bool t_success;
    
    t_success = true;
    if (p_cards != nil)
	{
		OXTCard *cptr = p_cards;
		do
		{
            if (p_all || cptr -> countme(p_id, False))
            {
                OXTStringRef t_name;
                cptr -> GetShortName(ctxt, t_name);
                t_success = !ctxt . HasError();
                if (t_success)
                    t_success = t_names . Push(t_name);
            }
            cptr = cptr -> next();
		}
		while (cptr != p_cards && t_success);
	}
    
    t_names . Take(r_names, r_count);
}

// OXT-Beyond: false for every object until a script sets it, so that a menu bar
// or a pop-up menu that has had a hiliteColor all along is drawn as it was. It is
// not saved with the stack
void OXTObject::GetMenuUsesHiliteColor(OXTExecContext& ctxt, bool& r_value)
{
    r_value = m_menu_uses_hilite_color;
}

void OXTObject::SetMenuUsesHiliteColor(OXTExecContext& ctxt, bool p_value)
{
    if (m_menu_uses_hilite_color == p_value)
        return;
    m_menu_uses_hilite_color = p_value;
    Redraw();
}

void OXTObject::GetTheme(OXTExecContext& ctxt, intenum_t& r_theme)
{
    r_theme = m_theme;
}

void OXTObject::SetTheme(OXTExecContext& ctxt, intenum_t p_theme)
{
    m_theme = OXTInterfaceTheme(p_theme);
    
    // Changing the theme probably changed the font
    if (recomputefonts(parent ? parent->m_font : nil, true))
        recompute();
    
    Redraw();
}

void OXTObject::GetEffectiveTheme(OXTExecContext& ctxt, intenum_t& r_theme)
{
    r_theme = gettheme();
}

void OXTObject::GetThemeControlType(OXTExecContext& ctxt, intenum_t& r_theme)
{
    r_theme = m_theme_type;
}

void OXTObject::SetThemeControlType(OXTExecContext& ctxt, intenum_t p_theme)
{
    m_theme_type = OXTPlatformControlType(p_theme);
    
    // Changing the theming type probably changed the font
    if (recomputefonts(parent ? parent->m_font : nil, true))
        recompute();
    
    Redraw();
}

void OXTObject::GetEffectiveThemeControlType(OXTExecContext& ctxt, intenum_t& r_theme)
{
    r_theme = getcontroltype();
}

void OXTObject::GetScriptStatus(OXTExecContext& ctxt, intenum_t& r_status)
{
    if (m_script . HasMistake())
        r_status = kOXTInterfaceScriptStatusError;
    else if (gethandlers() == nil && flags & F_SCRIPT)
        r_status = kOXTInterfaceScriptStatusUncompiled;
    else
        r_status = kOXTInterfaceScriptStatusCompiled;
}

///////////////////////////////////////////////////////////////////////////////
//
//  REFLECTIVE PROPERTIES - MOVED FROM DEVELOPMENT ENGINE 8.1.5-rc-1 ONWARDS
//

/* This functions are designed for, and should only be used for
 * revAvailableHandlers as they are tied to its requirements at present. */
static bool OXTObjectListAppendObject(OXTObjectList *&x_list, OXTObject *p_object)
{
	if (x_list != nil)
	{
		OXTObjectList *t_object;
		t_object = x_list;
		
		do
		{
			if (t_object->getobject() == p_object)
				return true;
			t_object = t_object->next();
		}
		while (t_object != x_list);
	}

	OXTObjectList *t_newobject;
	t_newobject = nil;
	
    /* Make sure the object's script is compiled so that we can enumerate the
     * handlers, assuming it compiles. */
    p_object -> parsescript(False);
    
	t_newobject = new (nothrow) OXTObjectList(p_object);
	
	if (t_newobject == nil)
		return false;
	
	if (x_list == nil)
		x_list = t_newobject;
	else
		x_list->append(t_newobject);
	
	return true;
}

static bool OXTObjectListAppendObjectAndBehaviors(OXTObjectList *&x_list, OXTObject *p_object)
{
    if (!OXTObjectListAppendObject(x_list, p_object))
    {
        return false;
    }
    
    OXTParentScript *t_parent_script = p_object->getparentscript();
    while(t_parent_script != nullptr)
    {
        // If the behavior is blocked, then there are no more behaviors in the
        // chain.
        if (t_parent_script->IsBlocked())
        {
            break;
        }
        
        OXTObject *t_parent_object = t_parent_script->GetObject();
        
        // If the behavior object has been deleted, then it won't currently be
        // blocked, but will have a null object.
        if (t_parent_object == nullptr)
        {
            break;
        }
        
        // We have a parent object, so add it.
        if (!OXTObjectListAppendObject(x_list, t_parent_object))
        {
            return false;
        }
        
        t_parent_script = t_parent_object->getparentscript();
    }
    
    return true;
}

static bool OXTObjectListAppendObjectList(OXTObjectList *&x_list, OXTObjectList *p_list)
{
	bool t_success;
	t_success = true;
	
	if (p_list != nil)
	{
		OXTObjectList *t_object;
		t_object = p_list;
		
		do
		{
			if (!t_object->getremoved())
				t_success = OXTObjectListAppendObjectAndBehaviors(x_list, t_object->getobject());
			t_object = t_object->next();
		}
		while (t_success && t_object != p_list);
	}
	
	return t_success;
}

static void OXTObjectListFree(OXTObjectList *p_list)
{
	while (p_list != nil)
	{
		OXTObjectList *t_item = p_list->remove(p_list);
		delete t_item;
	}
}

void OXTObject::GetRevAvailableHandlers(OXTExecContext& ctxt, uindex_t& r_count, OXTStringRef*& r_handlers)
{
    // MW-2010-07-09: [[ Bug 8848 ]] Previously scripts were being compiled into
    //   separate hlists causing script local variable loss in the behavior
    //   case. Instead we just use parsescript in non-reporting mode.
    
    parsescript(False);
    if (gethandlers() == nil)
    {
        r_count = 0;
        return;
    }
    
    gethandlers() -> enumerate(ctxt, true, true, r_count, r_handlers);
}

static bool get_message_path_object_list_for_object(OXTObject* p_object, OXTObjectList*& r_object_list)
{
    
    bool t_success;
    
    OXTObjectList *t_object_list;
    t_object_list = nil;
    
    t_success = OXTObjectListAppendObjectList(t_object_list, OXTMessagePathGetScripts(true));
    
    for (OXTObject *t_object = p_object; t_success && t_object != NULL; t_object = t_object -> getparent())
    {
        t_success = OXTObjectListAppendObjectAndBehaviors(t_object_list, t_object);
    }
    
    if (t_success)
        t_success = OXTObjectListAppendObjectList(t_object_list, OXTMessagePathGetScripts(false));
    
    for (uindex_t i = 0; t_success && i < OXTMessagePathCountStacksInUse(); i++)
    {
        OXTStack *t_stack = OXTMessagePathGetStackInUse(i);
        if (t_stack == p_object)
            continue;
        t_success = OXTObjectListAppendObjectAndBehaviors(t_object_list, t_stack);
    }
    
    if (!t_success && t_object_list)
    {
        OXTObjectListFree(t_object_list);
        t_object_list = nil;
    }
    
    r_object_list = t_object_list;
    
    return t_success;
}

void OXTObject::GetEffectiveRevAvailableHandlers(OXTExecContext& ctxt, uindex_t& r_count, OXTStringRef*& r_handlers)
{
    OXTAutoArray<OXTStringRef> t_handlers;
    
    bool t_success;
    t_success = true;
    
    // IM-2014-02-25: [[ Bug 11841 ]] Collect non-repeating objects in the message path
    OXTObjectList *t_object_list = nil;
    if (t_success)
        t_success = get_message_path_object_list_for_object(this, t_object_list);
    
    // IM-2014-02-25: [[ Bug 11841 ]] Enumerate the handlers for each object
    if (t_success)
    {
        OXTObjectList *t_object_ref;
        t_object_ref = t_object_list;
        do
        {
            // AL-2014-05-23: [[ Bug 12491 ]] The object list checks for uniqueness,
            //  so no need to check if the object is itself a frontscript.
            
            OXTHandlerlist *t_handler_list;
            
            if (!t_object_ref -> getremoved() && t_object_ref -> getobject() -> getstack() -> iskeyed())
                t_handler_list = t_object_ref -> getobject() -> gethandlers();
            else
                t_handler_list = NULL;
            
            if (t_handler_list != NULL)
            {
                OXTStringRef *t_handler_array;
                t_handler_array = nil;
                uindex_t t_count;
                
                t_handler_list -> enumerate(ctxt, t_object_ref->getobject() == this, true, t_count, t_handler_array);
            
                for (uindex_t i = 0; i < t_count; i++)
                    OXTOrTellScript(t_handlers . Push(t_handler_array[i]));
                
                OXTMemoryDeleteArray(t_handler_array);
            }
            
            t_object_ref = t_object_ref -> next();
        }
        while(t_object_ref != t_object_list);
    }
    
    OXTObjectListFree(t_object_list);
     
    t_handlers . Take(r_handlers, r_count);
}

void OXTObject::GetRevAvailableVariablesNonArray(OXTExecContext& ctxt, OXTStringRef& r_variables)
{
    GetRevAvailableVariables(ctxt, nil, r_variables);
}

void OXTObject::GetRevAvailableVariables(OXTExecContext& ctxt, OXTNameRef p_key, OXTStringRef& r_variables)
{
    // OK-2008-04-23 : Added for script editor
    if (gethandlers() == NULL)
    {
        r_variables = OXTValueRetain(kOXTEmptyString);
        return;
    }
    // A handler can be specified using array notation in the form <handler_type>,<handler_name>.
    // Where handler type is a single letter using the same conventation as the revAvailableHandlers.
    //
    // If a handler is specified, the list of variables for that handler is returned in the same format
    // as the variableNames property.
    //
    // If no handler is specified, the property returns the list of script locals for the object followed
    // by the list of script-declared globals.
    //
    // At the moment, no errors are thrown, just returns empty if it doesn't like something.
    if (p_key == nil)
    {
        OXTAutoListRef t_list;
        if (!OXTListCreateMutable('\n', &t_list))
            return;
        
        OXTAutoListRef t_global_list, t_local_list;
        
        if (!(gethandlers()->getlocalnames(&t_local_list) &&
              OXTListAppend(*t_list, *t_local_list)))
        {
            ctxt . Throw();
            return;
        }
        
        if (!(gethandlers()->getglobalnames(&t_global_list) &&
                OXTListAppend(*t_list, *t_global_list)))
        {
            ctxt . Throw();
            return;
        }
        
        if (!OXTListCopyAsString(*t_list, r_variables))
            ctxt . Throw();
        return;
    }

    
    OXTStringRef t_key;
    t_key = OXTNameGetString(p_key);
    
    // The handler name begins after the comma character
    OXTAutoStringRef t_handler_name;
    uindex_t t_comma_offset;
    if (!OXTStringFirstIndexOfChar(t_key, ',', 0, kOXTCompareExact, t_comma_offset))
    {
        r_variables = OXTValueRetain(kOXTEmptyString);
        return;
    }
    
    if (!OXTStringCopySubstring(t_key, OXTRangeMake(t_comma_offset + 1, OXTStringGetLength(t_key) - t_comma_offset - 1), &t_handler_name))
    {
        ctxt . Throw();
        return;
    }
    
    // The handler code must be the first char of the string
    const char_t t_handler_code = OXTStringGetNativeCharAtIndex(t_key, 0);
    
    Handler_type t_handler_type;
    switch (t_handler_code)
    {
        case 'M':
            t_handler_type = HT_MESSAGE;
            break;
        case 'C':
            t_handler_type = HT_MESSAGE;
            break;
        case 'F':
            t_handler_type = HT_FUNCTION;
            break;
        case 'G':
            t_handler_type = HT_GETPROP;
            break;
        case 'S':
            t_handler_type = HT_SETPROP;
            break;
        case 'A':
            t_handler_type = HT_AFTER;
            break;
        case 'B':
            t_handler_type = HT_BEFORE;
            break;
        default:
            t_handler_type = HT_MESSAGE;
            break;
    }
    
    Exec_stat t_status;
    OXTNewAutoNameRef t_name;
    if (!OXTNameCreate(*t_handler_name, &t_name))
    {
        ctxt . Throw();
        return;
    }
    // The handler list class allows us to locate the handler, just return empty if it can't be found.
    OXTHandler *t_handler;
    t_status = gethandlers() -> findhandler(t_handler_type, *t_name, t_handler);

    if (t_status == ES_NORMAL)
    {
        OXTAutoListRef t_list;
        if (!t_handler -> getvarnames(true, &t_list) ||
            !OXTListCopyAsString(*t_list, r_variables))
            ctxt . Throw();
    }
    else
        r_variables = nil;
}

void OXTObject::GetRevScriptDescription(OXTExecContext& ctxt, OXTValueRef& r_desc)
{
    if (!getstack() -> iskeyed())
    {
        ctxt . LegacyThrow(EE_STACK_NOKEY);
        return;
    }
    
    OXTAutoValueRefBase<OXTScriptObjectRef> t_object_ref;
    if (!OXTEngineScriptObjectCreate(this, 0, &t_object_ref))
    {
        ctxt.Throw();
        return;
    }
    
    OXTValueRef t_desc = OXTEngineExecDescribeScriptOfScriptObject(*t_object_ref);
    if (t_desc == nil)
    {
        ctxt.Throw();
        return;
    }
    
    if (!OXTExtensionConvertToScriptType(ctxt, t_desc))
    {
        OXTValueRelease(t_desc);
        ctxt.Throw();
        return;
    }

    r_desc = t_desc;
}

void OXTObject::GetEffectiveRevScriptDescription(OXTExecContext& ctxt, OXTValueRef& r_descriptions)
{
    bool t_success;
    
    OXTAutoArrayRef t_descriptions;
    t_success = OXTArrayCreateMutable(&t_descriptions);
    
    OXTObjectList *t_object_list = nil;
    if (t_success)
        t_success = get_message_path_object_list_for_object(this, t_object_list);
    
    if (t_success)
    {
        OXTObjectList *t_object_ref;
        t_object_ref = t_object_list;
        
        index_t t_index = 1;
        do
        {
            if (!t_object_ref -> getremoved() && t_object_ref -> getobject() -> getstack() -> iskeyed())
            {
                OXTAutoValueRefBase<OXTScriptObjectRef> t_script_object_ref;
                if (t_success)
                    t_success = OXTEngineScriptObjectCreate(t_object_ref -> getobject(), 0, &t_script_object_ref);
                
                OXTAutoArrayRef t_description;
                if (t_success)
                {
                    t_description.Give(OXTEngineExecDescribeScriptOfScriptObject(*t_script_object_ref,
                                                                                t_object_ref -> getobject() == this));
                    t_success = t_description.IsSet();
                }
                    
                OXTAutoArrayRef t_object_description;
                if (t_success)
                {
                    OXTAutoStringRef t_object_id;
                    t_object_ref -> getobject() -> GetLongId(ctxt, 0, &t_object_id);
                    
                    OXTNameRef t_keys[2];
                    t_keys[0] = OXTNAME("object");
                    t_keys[1] = OXTNAME("description");
                    
                    OXTValueRef t_values[2];
                    t_values[0] = *t_object_id;
                    t_values[1] = *t_description;
                    
                    t_success = OXTArrayCreate(false,
                                              t_keys,
                                              t_values,
                                              sizeof(t_keys) / sizeof(t_keys[0]),
                                              &t_object_description);
                }
                
                if (t_success)
                    t_success = OXTArrayStoreValueAtIndex(*t_descriptions,
                                                         t_index,
                                                         *t_object_description);
                
                ++t_index;
                
            }
            
            t_object_ref = t_object_ref -> prev();
        }
        while(t_success && t_object_ref != t_object_list);
    }
    
    OXTObjectListFree(t_object_list);
    
    OXTValueRef t_value;
    if (t_success)
    {
        t_value = t_descriptions.Take();
        t_success = OXTExtensionConvertToScriptType(ctxt, t_value);
        if (!t_success)
        {
            OXTValueRelease(t_value);
        }
    }
    
    if (!t_success)
        ctxt . Throw();
    else
        r_descriptions = t_value;
}

void OXTObject::GetRevBehaviorUses(OXTExecContext& ctxt, OXTArrayRef& r_objects)
{
    if (!OXTParentScript::CopyUses(this, r_objects))
    {
        ctxt.Throw();
        return;
    }
}

