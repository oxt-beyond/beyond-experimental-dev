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

#include "globals.h"
#include "interface-settings.h"
#include "object.h"
#include "stack.h"
#include "cdata.h"
#include "objptr.h"
#include "field.h"
#include "field-host.h"
#include "object.h"
#include "button.h"
#include "card.h"
#include "exec.h"
#include "util.h"
#include "group.h"
#include "image.h"
#include "menuparse.h"
#include "stacklst.h"
#include "font.h"
#include "scrolbar.h"
#include "scrollmessages.h"
#include "paragraf.h"

#include "exec-interface.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

OXTPropertyInfo OXTField::kProperties[] =
{
	DEFINE_RW_OBJ_PROPERTY(P_AUTO_TAB, Bool, OXTField, AutoTab)
	DEFINE_RW_OBJ_PROPERTY(P_DONT_SEARCH, Bool, OXTField, DontSearch)
	DEFINE_RW_OBJ_PROPERTY(P_DONT_WRAP, Bool, OXTField, DontWrap)
	DEFINE_RW_OBJ_PROPERTY(P_FIXED_HEIGHT, Bool, OXTField, FixedHeight)
	DEFINE_RW_OBJ_PROPERTY(P_LOCK_TEXT, Bool, OXTField, LockText)
	DEFINE_RW_OBJ_PROPERTY(P_SHARED_TEXT, Bool, OXTField, SharedText)
	DEFINE_RW_OBJ_PROPERTY(P_SHOW_LINES, Bool, OXTField, ShowLines)
	DEFINE_RW_OBJ_PROPERTY(P_HGRID, Bool, OXTField, HGrid)
	DEFINE_RW_OBJ_PROPERTY(P_VGRID, Bool, OXTField, VGrid)
	DEFINE_RW_OBJ_ENUM_PROPERTY(P_STYLE, InterfaceFieldStyle, OXTField, Style)
	DEFINE_RW_OBJ_PROPERTY(P_AUTO_HILITE, Bool, OXTField, AutoHilite)
	DEFINE_RW_OBJ_PROPERTY(P_AUTO_ARM, Bool, OXTField, AutoArm)
	DEFINE_RW_OBJ_PROPERTY(P_FIRST_INDENT, Int16, OXTField, FirstIndent)
	DEFINE_RW_OBJ_PROPERTY(P_WIDE_MARGINS, Bool, OXTField, WideMargins)
	DEFINE_RW_OBJ_PROPERTY(P_HSCROLL, Int32, OXTField, HScroll)
	DEFINE_RW_OBJ_PROPERTY(P_VSCROLL, Int32, OXTField, VScroll)
	DEFINE_RW_OBJ_PROPERTY(P_HSCROLLBAR, Bool, OXTField, HScrollbar)
	DEFINE_RW_OBJ_PROPERTY(P_VSCROLLBAR, Bool, OXTField, VScrollbar)
	DEFINE_RW_OBJ_PROPERTY(P_SCROLLBAR_WIDTH, UInt16, OXTField, ScrollbarWidth)
	DEFINE_RO_OBJ_PROPERTY(P_FORMATTED_WIDTH, Int16, OXTField, FormattedWidth)
	DEFINE_RO_OBJ_PROPERTY(P_FORMATTED_HEIGHT, Int16, OXTField, FormattedHeight)
	DEFINE_RW_OBJ_PROPERTY(P_LIST_BEHAVIOR, Bool, OXTField, ListBehavior)
	DEFINE_RW_OBJ_PROPERTY(P_MULTIPLE_HILITES, Bool, OXTField, MultipleHilites)
	DEFINE_RW_OBJ_PROPERTY(P_NONCONTIGUOUS_HILITES, Bool, OXTField, NoncontiguousHilites)
    DEFINE_RW_OBJ_ENUM_PROPERTY(P_CURSORMOVEMENT, InterfaceFieldCursorMovement, OXTField, CursorMovement)
    DEFINE_RW_OBJ_ENUM_PROPERTY(P_TEXTDIRECTION, InterfaceTextDirection, OXTField, TextDirection)
	DEFINE_RW_OBJ_PART_PROPERTY(P_TEXT, String, OXTField, Text)
	DEFINE_RW_OBJ_PART_PROPERTY(P_UNICODE_TEXT, BinaryString, OXTField, UnicodeText)
	DEFINE_RW_OBJ_PART_NON_EFFECTIVE_PROPERTY(P_HTML_TEXT, Any, OXTField, HtmlText)
	DEFINE_RO_OBJ_PART_EFFECTIVE_PROPERTY(P_HTML_TEXT, Any, OXTField, HtmlText)
	DEFINE_RW_OBJ_PART_PROPERTY(P_RTF_TEXT, String, OXTField, RtfText)
	DEFINE_RW_OBJ_PART_NON_EFFECTIVE_PROPERTY(P_STYLED_TEXT, Array, OXTField, StyledText)
	DEFINE_RO_OBJ_PART_EFFECTIVE_PROPERTY(P_STYLED_TEXT, Array, OXTField, StyledText)
	DEFINE_RO_OBJ_PART_NON_EFFECTIVE_PROPERTY(P_FORMATTED_STYLED_TEXT, Array, OXTField, FormattedStyledText)
	DEFINE_RO_OBJ_PART_EFFECTIVE_PROPERTY(P_FORMATTED_STYLED_TEXT, Array, OXTField, FormattedStyledText)
	DEFINE_RO_OBJ_PART_PROPERTY(P_PLAIN_TEXT, String, OXTField, PlainText)
	DEFINE_RO_OBJ_PART_PROPERTY(P_UNICODE_PLAIN_TEXT, BinaryString, OXTField, UnicodePlainText)
	DEFINE_RW_OBJ_PART_PROPERTY(P_FORMATTED_TEXT, String, OXTField, FormattedText)
	DEFINE_RW_OBJ_PART_PROPERTY(P_UNICODE_FORMATTED_TEXT, BinaryString, OXTField, UnicodeFormattedText)
	DEFINE_RW_OBJ_PROPERTY(P_LABEL, String, OXTField, Label)
	DEFINE_RW_OBJ_PROPERTY(P_TOGGLE_HILITE, Bool, OXTField, ToggleHilite)
	DEFINE_RW_OBJ_PROPERTY(P_3D_HILITE, Bool, OXTField, ThreeDHilite)
	DEFINE_RO_OBJ_PART_ENUM_PROPERTY(P_ENCODING, InterfaceEncoding, OXTField, Encoding)
	DEFINE_RW_OBJ_LIST_PROPERTY(P_HILITED_LINES, ItemsOfLooseUInt, OXTField, HilitedLines)
    DEFINE_RW_OBJ_PART_CUSTOM_PROPERTY(P_FLAGGED_RANGES, InterfaceFieldRanges, OXTField, FlaggedRanges)
    DEFINE_RW_OBJ_LIST_PROPERTY(P_TAB_STOPS, ItemsOfLooseUInt, OXTField, TabStops)
    DEFINE_RW_OBJ_CUSTOM_PROPERTY(P_TAB_ALIGN, InterfaceFieldTabAlignments, OXTField, TabAlignments)
    DEFINE_RW_OBJ_LIST_PROPERTY(P_TAB_WIDTHS, ItemsOfLooseUInt, OXTField, TabWidths)
    DEFINE_RO_OBJ_LIST_PROPERTY(P_PAGE_HEIGHTS, LinesOfLooseUInt, OXTField, PageHeights)
    DEFINE_RO_OBJ_CUSTOM_PROPERTY(P_PAGE_RANGES, InterfaceFieldRanges, OXTField, PageRanges)
    
    DEFINE_RW_OBJ_ENUM_PROPERTY(P_KEYBOARD_TYPE, InterfaceKeyboardType, OXTField, KeyboardType)
    DEFINE_RW_OBJ_ENUM_PROPERTY(P_RETURN_KEY_TYPE, InterfaceReturnKeyType, OXTField, ReturnKeyType)

    DEFINE_RW_OBJ_NON_EFFECTIVE_OPTIONAL_ENUM_PROPERTY(P_TEXT_ALIGN, InterfaceTextAlign, OXTField, TextAlign)
	DEFINE_RO_OBJ_EFFECTIVE_ENUM_PROPERTY(P_TEXT_ALIGN, InterfaceTextAlign, OXTField, TextAlign)
    
	DEFINE_RW_OBJ_CHAR_CHUNK_PROPERTY(P_TEXT, String, OXTField, Text)
	DEFINE_RW_OBJ_CHAR_CHUNK_PROPERTY(P_UNICODE_TEXT, BinaryString, OXTField, UnicodeText)
	DEFINE_RO_OBJ_CHAR_CHUNK_PROPERTY(P_PLAIN_TEXT, String, OXTField, PlainText)
	DEFINE_RO_OBJ_CHAR_CHUNK_PROPERTY(P_UNICODE_PLAIN_TEXT, BinaryString, OXTField, UnicodePlainText)
	DEFINE_RO_OBJ_CHAR_CHUNK_PROPERTY(P_FORMATTED_TEXT, String, OXTField, FormattedText)
	DEFINE_RO_OBJ_CHAR_CHUNK_PROPERTY(P_UNICODE_FORMATTED_TEXT, BinaryString, OXTField, UnicodeFormattedText)
	DEFINE_RW_OBJ_CHAR_CHUNK_PROPERTY(P_RTF_TEXT, String, OXTField, RtfText)
	DEFINE_RW_OBJ_CHAR_CHUNK_NON_EFFECTIVE_PROPERTY(P_HTML_TEXT, Any, OXTField, HtmlText)
	DEFINE_RO_OBJ_CHAR_CHUNK_EFFECTIVE_PROPERTY(P_HTML_TEXT, Any, OXTField, EffectiveHtmlText)
	DEFINE_RW_OBJ_CHAR_CHUNK_NON_EFFECTIVE_PROPERTY(P_STYLED_TEXT, Array, OXTField, StyledText)
	DEFINE_RO_OBJ_CHAR_CHUNK_EFFECTIVE_PROPERTY(P_STYLED_TEXT, Array, OXTField, EffectiveStyledText)
	DEFINE_RO_OBJ_CHAR_CHUNK_NON_EFFECTIVE_PROPERTY(P_FORMATTED_STYLED_TEXT, Array, OXTField, FormattedStyledText)
	DEFINE_RO_OBJ_CHAR_CHUNK_EFFECTIVE_PROPERTY(P_FORMATTED_STYLED_TEXT, Array, OXTField, EffectiveFormattedStyledText)

    // AL-2014-05-27: [[ Bug 12511 ]] charIndex is a char chunk property
	DEFINE_RO_OBJ_CHAR_CHUNK_PROPERTY(P_CHAR_INDEX, UInt32, OXTField, CharIndex)
	DEFINE_RO_OBJ_CHAR_CHUNK_PROPERTY(P_LINE_INDEX, UInt32, OXTField, LineIndex)
	DEFINE_RO_OBJ_CHAR_CHUNK_PROPERTY(P_FORMATTED_TOP, Int32, OXTField, FormattedTop)
	DEFINE_RO_OBJ_CHAR_CHUNK_PROPERTY(P_FORMATTED_LEFT, Int32, OXTField, FormattedLeft)
	DEFINE_RO_OBJ_CHAR_CHUNK_PROPERTY(P_FORMATTED_WIDTH, Int32, OXTField, FormattedWidth)
	DEFINE_RO_OBJ_CHAR_CHUNK_PROPERTY(P_FORMATTED_HEIGHT, Int32, OXTField, FormattedHeight)
	DEFINE_RO_OBJ_CHAR_CHUNK_PROPERTY(P_FORMATTED_RECT, Rectangle32, OXTField, FormattedRect)
	DEFINE_RW_OBJ_CHAR_CHUNK_PROPERTY(P_LINK_TEXT, String, OXTField, LinkText)
	DEFINE_RW_OBJ_CHAR_CHUNK_PROPERTY(P_IMAGE_SOURCE, String, OXTField, ImageSource)
	DEFINE_RW_OBJ_CHAR_CHUNK_PROPERTY(P_METADATA, String, OXTField, Metadata)
	DEFINE_RW_OBJ_LINE_CHUNK_PROPERTY(P_METADATA, String, OXTField, Metadata)
	// PM-2015-07-06: [[ Bug 15577 ]] "visited" property should be RW
	DEFINE_RW_OBJ_CHAR_CHUNK_PROPERTY(P_VISITED, Bool, OXTField, Visited)
	DEFINE_RO_OBJ_CHAR_CHUNK_ENUM_PROPERTY(P_ENCODING, InterfaceEncoding, OXTField, Encoding)
	DEFINE_RW_OBJ_CHAR_CHUNK_MIXED_PROPERTY(P_FLAGGED, Bool, OXTField, Flagged)
	DEFINE_RW_OBJ_CHAR_CHUNK_CUSTOM_PROPERTY(P_FLAGGED_RANGES, InterfaceFieldRanges, OXTField, FlaggedRanges)
	DEFINE_RW_OBJ_LINE_CHUNK_MIXED_ENUM_PROPERTY(P_LIST_STYLE, InterfaceListStyle, OXTField, ListStyle)
	DEFINE_RW_OBJ_LINE_CHUNK_MIXED_PROPERTY(P_LIST_DEPTH, OptionalUInt16, OXTField, ListDepth)
	DEFINE_RW_OBJ_LINE_CHUNK_MIXED_PROPERTY(P_LIST_INDENT, OptionalInt16, OXTField, ListIndent)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_LIST_INDEX, OptionalUInt16, OXTField, ListIndex)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_LIST_INDEX, UInt16, OXTField, ListIndex)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_FIRST_INDENT, OptionalInt16, OXTField, FirstIndent)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_FIRST_INDENT, Int16, OXTField, FirstIndent)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_LEFT_INDENT, OptionalInt16, OXTField, LeftIndent)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_LEFT_INDENT, Int16, OXTField, LeftIndent)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_RIGHT_INDENT, OptionalInt16, OXTField, RightIndent)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_RIGHT_INDENT, Int16, OXTField, RightIndent)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_OPTIONAL_ENUM_PROPERTY(P_TEXT_ALIGN, InterfaceTextAlign, OXTField, TextAlign)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_ENUM_PROPERTY(P_TEXT_ALIGN, InterfaceTextAlign, OXTField, TextAlign)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_SPACE_ABOVE, OptionalUInt16, OXTField, SpaceAbove)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_SPACE_ABOVE, UInt16, OXTField, SpaceAbove)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_SPACE_BELOW, OptionalUInt16, OXTField, SpaceBelow)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_SPACE_BELOW, UInt16, OXTField, SpaceBelow)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_LIST_PROPERTY(P_TAB_STOPS, ItemsOfLooseUInt, OXTField, TabStops)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_LIST_PROPERTY(P_TAB_STOPS, ItemsOfLooseUInt, OXTField, TabStops)
    DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_TAB_ALIGN, InterfaceFieldTabAlignments, OXTField, TabAlignments)
    DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_TAB_ALIGN, InterfaceFieldTabAlignments, OXTField, TabAlignments)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_BORDER_WIDTH, OptionalUInt8, OXTField, BorderWidth)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_BORDER_WIDTH, UInt8, OXTField, BorderWidth)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_BACK_COLOR, InterfaceNamedColor, OXTField, BackColor)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_BACK_COLOR, InterfaceNamedColor, OXTField, BackColor)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_BORDER_COLOR, InterfaceNamedColor, OXTField, BorderColor)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_BORDER_COLOR, InterfaceNamedColor, OXTField, BorderColor)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_HGRID, OptionalBool, OXTField, HGrid)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_HGRID, Bool, OXTField, HGrid)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_VGRID, OptionalBool, OXTField, VGrid)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_VGRID, Bool, OXTField, VGrid)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_DONT_WRAP, OptionalBool, OXTField, DontWrap)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_DONT_WRAP, Bool, OXTField, DontWrap)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_PADDING, OptionalUInt8, OXTField, Padding)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_PADDING, UInt8, OXTField, Padding)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_LIST_PROPERTY(P_TAB_WIDTHS, ItemsOfLooseUInt, OXTField, TabWidths)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_LIST_PROPERTY(P_TAB_WIDTHS, ItemsOfLooseUInt, OXTField, TabWidths)
	DEFINE_RW_OBJ_LINE_CHUNK_MIXED_PROPERTY(P_INVISIBLE, Bool, OXTField, Invisible)
    DEFINE_RW_OBJ_LINE_CHUNK_MIXED_PROPERTY(P_VISIBLE, Bool, OXTField, Visible)
    
	DEFINE_RW_OBJ_CHAR_CHUNK_NON_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_FORE_COLOR, InterfaceNamedColor, OXTField, ForeColor)
    DEFINE_RO_OBJ_CHAR_CHUNK_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_FORE_COLOR, InterfaceNamedColor, OXTField, ForeColor)
    DEFINE_RW_OBJ_CHAR_CHUNK_NON_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_BACK_COLOR, InterfaceNamedColor, OXTField, BackColor)
    DEFINE_RO_OBJ_CHAR_CHUNK_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_BACK_COLOR, InterfaceNamedColor, OXTField, BackColor)
    DEFINE_RW_OBJ_CHAR_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_TEXT_FONT, OptionalString, OXTField, TextFont)
    DEFINE_RO_OBJ_CHAR_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_TEXT_FONT, OptionalString, OXTField, TextFont)
    DEFINE_RW_OBJ_CHAR_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_TEXT_SIZE, OptionalUInt16, OXTField, TextSize)
    DEFINE_RO_OBJ_CHAR_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_TEXT_SIZE, UInt16, OXTField, TextSize)
	DEFINE_RW_OBJ_CHAR_CHUNK_NON_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_TEXT_STYLE, InterfaceTextStyle, OXTField, TextStyle)
	DEFINE_RO_OBJ_CHAR_CHUNK_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_TEXT_STYLE, InterfaceTextStyle, OXTField, TextStyle)
	DEFINE_RW_OBJ_CHAR_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_TEXT_SHIFT, OptionalInt16, OXTField, TextShift)
	DEFINE_RO_OBJ_CHAR_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_TEXT_SHIFT, Int16, OXTField, TextShift)
    
    DEFINE_RW_OBJ_CHAR_CHUNK_NON_EFFECTIVE_MIXED_ARRAY_PROPERTY(P_TEXT_STYLE, OptionalBool, OXTField, TextStyleElement)
	DEFINE_RO_OBJ_CHAR_CHUNK_EFFECTIVE_MIXED_ARRAY_PROPERTY(P_TEXT_STYLE, Bool, OXTField, TextStyleElement)
};

OXTObjectPropertyTable OXTField::kPropertyTable =
{
	&OXTControl::kPropertyTable,
	sizeof(kProperties) / sizeof(kProperties[0]),
	&kProperties[0],
	nil,
};

////////////////////////////////////////////////////////////////////////////////

enum OXTInterfaceFieldStyle
{
	kOXTFieldStyleScrolling,
	kOXTFieldStyleRectangle,
	kOXTFieldStyleTransparent,
	kOXTFieldStyleShadow,
	kOXTFieldStyleShowBorder,
};

//////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceFieldStyleElementInfo[] =
{	
	{ OXTscrollingstring, kOXTFieldStyleScrolling, false },
	{ OXTrectanglestring, kOXTFieldStyleRectangle, false },
	{ OXTtransparentstring, kOXTFieldStyleTransparent, false },
	{ OXTshadowstring, kOXTFieldStyleShadow, false },
	{ OXTopaquestring, kOXTFieldStyleShowBorder, false },
};

static OXTExecEnumTypeElementInfo _kOXTInterfaceFieldCursorMovementElementInfo[] =
{
    { "default", kOXTFieldCursorMovementDefault, false },
    { "visual", kOXTFieldCursorMovementVisual, false },
    { "logical", kOXTFieldCursorMovementLogical, false },
};

static OXTExecEnumTypeElementInfo _kOXTInterfaceTextDirectionElementInfo[] =
{
    { "auto", kOXTTextDirectionAuto, false },
    { "rtl", kOXTTextDirectionRTL, false },
    { "ltr", kOXTTextDirectionLTR, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceFieldStyleTypeInfo =
{
	"Interface.FieldStyle",
	sizeof(_kOXTInterfaceFieldStyleElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceFieldStyleElementInfo
};

static OXTExecEnumTypeInfo _kOXTInterfaceFieldCursorMovementTypeInfo =
{
    "Interface.CursorMovement",
    sizeof(_kOXTInterfaceFieldCursorMovementElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
    _kOXTInterfaceFieldCursorMovementElementInfo
};

static OXTExecEnumTypeInfo _kOXTInterfaceTextDirectionTypeInfo =
{
    "Interface.TextDirection",
    sizeof(_kOXTInterfaceTextDirectionElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
    _kOXTInterfaceTextDirectionElementInfo
};

static OXTExecEnumTypeElementInfo _kOXTInterfaceKeyboardTypeElementInfo[] =
{
    { "", kOXTInterfaceKeyboardTypeNone, false},
    { "default", kOXTInterfaceKeyboardTypeDefault, false},
    { "alphabet", kOXTInterfaceKeyboardTypeAlphabet, false},
    { "numeric", kOXTInterfaceKeyboardTypeNumeric, false},
    { "decimal", kOXTInterfaceKeyboardTypeDecimal, false},
    { "number", kOXTInterfaceKeyboardTypeNumber, false},
    { "phone", kOXTInterfaceKeyboardTypePhone, false},
    { "email", kOXTInterfaceKeyboardTypeEmail, false},
    { "url", kOXTInterfaceKeyboardTypeUrl, false},
    { "contact", kOXTInterfaceKeyboardTypeContact, false}
};

static OXTExecEnumTypeInfo _kOXTInterfaceKeyboardTypeTypeInfo =
{
    "Interface.KeyboardType",
    sizeof(_kOXTInterfaceKeyboardTypeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
    _kOXTInterfaceKeyboardTypeElementInfo
};

OXTExecEnumTypeInfo* kOXTInterfaceKeyboardTypeTypeInfo = &_kOXTInterfaceKeyboardTypeTypeInfo;

static OXTExecEnumTypeElementInfo _kOXTInterfaceReturnKeyTypeElementInfo[] =
{
    { "", kOXTInterfaceReturnKeyTypeNone, false},
    { "default", kOXTInterfaceReturnKeyTypeDefault, false},
    { "go", kOXTInterfaceReturnKeyTypeGo, false},
    { "google", kOXTInterfaceReturnKeyTypeGoogle, false},
    { "join", kOXTInterfaceReturnKeyTypeJoin, false},
    { "next", kOXTInterfaceReturnKeyTypeNext, false},
    { "route", kOXTInterfaceReturnKeyTypeRoute, false},
    { "search", kOXTInterfaceReturnKeyTypeSearch, false},
    { "send", kOXTInterfaceReturnKeyTypeSend, false},
    { "yahoo", kOXTInterfaceReturnKeyTypeYahoo, false},
    { "done", kOXTInterfaceReturnKeyTypeDone, false},
    { "emergency call", kOXTInterfaceReturnKeyTypeEmergencyCall, false}
};

static OXTExecEnumTypeInfo _kOXTInterfaceReturnKeyTypeTypeInfo =
{
    "Interface.ReturnKeyType",
    sizeof(_kOXTInterfaceReturnKeyTypeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
    _kOXTInterfaceReturnKeyTypeElementInfo
};

OXTExecEnumTypeInfo* kOXTInterfaceReturnKeyTypeTypeInfo = &_kOXTInterfaceReturnKeyTypeTypeInfo;

//////////

static void OXTInterfaceFieldRangesParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTInterfaceFieldRanges& r_output)
{
    uindex_t t_length;
	t_length = OXTStringGetLength(p_input);
    
    if (t_length == 0)
    {
        r_output . count = 0;
        return;
    }
    
	OXTAutoArray<OXTInterfaceFieldRange> t_list;
    
    bool t_success;
    t_success = true;
    
	uindex_t t_old_offset;
	t_old_offset = 0;
	uindex_t t_new_offset;
	t_new_offset = 0;
	
	while (t_success && t_old_offset <= t_length)
	{
		OXTAutoStringRef t_uintx2_string;
		OXTInterfaceFieldRange t_range;
		
		if (!OXTStringFirstIndexOfChar(p_input, '\n', t_old_offset, kOXTCompareExact, t_new_offset))
			t_new_offset = t_length;
		
        if (t_new_offset <= t_old_offset)
            break;
        
		if (t_success)
            t_success = OXTStringCopySubstring(p_input, OXTRangeMakeMinMax(t_old_offset, t_new_offset), &t_uintx2_string);
		
		if (t_success)
			t_success = OXTU_stoui4x2(*t_uintx2_string, t_range . start, t_range . end);
		
		if (t_success)
			t_success = t_list . Push(t_range);
		
		t_old_offset = t_new_offset + 1;
	}
	
	if (t_success)
    {
        t_list . Take(r_output . ranges, r_output . count);
        return;
    }
    
	ctxt . Throw();
}

static void OXTInterfaceFieldRangesFormat(OXTExecContext& ctxt, const OXTInterfaceFieldRanges& p_input, OXTStringRef& r_output)
{
    if (p_input . count == 0)
    {
        r_output = OXTValueRetain(kOXTEmptyString);
        return;
    }
    
	OXTAutoStringRef t_list;
	bool t_success;
	t_success = OXTStringCreateMutable(0, &t_list);
	
	for (uindex_t i = 0; i < p_input . count && t_success; i++)
	{
        if (t_success && i != 0)
			t_success = OXTStringAppendNativeChar(*t_list, '\n');
		
		if (t_success)
			t_success = OXTStringAppendFormat(*t_list, "%d,%d",
			                                 p_input . ranges[i] . start,
			                                 p_input . ranges[i] . end);
	}
	
	if (t_success)
        t_success = OXTStringCopy(*t_list, r_output);
	
	if (t_success)
        return;
    
    ctxt . Throw();
}

static void OXTInterfaceFieldRangesFree(OXTExecContext& ctxt, OXTInterfaceFieldRanges& p_input)
{
}

static OXTExecCustomTypeInfo _kOXTInterfaceFieldRangesTypeInfo =
{
	"Interface.FieldRanges",
	sizeof(OXTInterfaceFieldRanges),
	(void *)OXTInterfaceFieldRangesParse,
	(void *)OXTInterfaceFieldRangesFormat,
	(void *)OXTInterfaceFieldRangesFree
};

//////////

static void OXTInterfaceFieldTabAlignmentsParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTInterfaceFieldTabAlignments& r_output)
{
	if (!OXTField::parsetabalignments(p_input, r_output.m_alignments, r_output.m_count))
		ctxt.Throw();
}

static void OXTInterfaceFieldTabAlignmentsFormat(OXTExecContext& ctxt, const OXTInterfaceFieldTabAlignments& p_input, OXTStringRef& r_output)
{
	if (!OXTField::formattabalignments(p_input.m_alignments, p_input.m_count, r_output))
		ctxt.Throw();
}

static void OXTInterfaceFieldTabAlignmentsFree(OXTExecContext& ctxt, OXTInterfaceFieldTabAlignments& p_input)
{
    OXTMemoryDelete(p_input.m_alignments);
}

static OXTExecCustomTypeInfo _kOXTInterfaceFieldTabAlignmentsTypeInfo =
{
    "Interface.FieldTabAlignments",
    sizeof(OXTInterfaceFieldTabAlignments),
    (void *)OXTInterfaceFieldTabAlignmentsParse,
    (void *)OXTInterfaceFieldTabAlignmentsFormat,
    (void *)OXTInterfaceFieldTabAlignmentsFree
};

//////////

OXTExecEnumTypeInfo *kOXTInterfaceFieldStyleTypeInfo = &_kOXTInterfaceFieldStyleTypeInfo;
OXTExecCustomTypeInfo *kOXTInterfaceFieldRangesTypeInfo = &_kOXTInterfaceFieldRangesTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceFieldCursorMovementTypeInfo = &_kOXTInterfaceFieldCursorMovementTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceTextDirectionTypeInfo = &_kOXTInterfaceTextDirectionTypeInfo;
OXTExecCustomTypeInfo *kOXTInterfaceFieldTabAlignmentsTypeInfo = &_kOXTInterfaceFieldTabAlignmentsTypeInfo;

////////////////////////////////////////////////////////////////////////////////

void OXTField::Relayout(bool reset, int4 xoffset, int4 yoffset)
{
	OXTScrollMessagesWait t_wait;

    // SN-2014-11-24: [[ Bug 14053 ]] do_recompute was always called with true in 6.x (needed for the text alignment)
    // SN-2014-12-18: [[ Bug 14161 ]] We don't want to recompute all the paragraphs of a field at any change
    do_recompute(reset);
    
	if (reset)
		resetparagraphs();
	hscroll(xoffset, False);
	vscroll(yoffset, False);
	resetscrollbars(True);
}

void OXTField::Redraw(bool reset, int4 xoffset, int4 yoffset)
{
	if (!opened)
		return;

    Relayout(reset, xoffset, yoffset);
	// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
	layer_redrawall();
}

void OXTField::Rewrap(void)
{
	if (!opened)
		return;

	OXTObjectKeeper t_keeper(this);

	int4 t_textx, t_texty;
	t_textx = textx;
	t_texty = texty;

	// Relayout goes to the start of the text and back to where the field was, and
	// a scrollbarDrag is sent for that. Settings such as the leftMargin send it.
	bool t_messages;
	t_messages = !getstate(CS_NO_MESSAGES);
	setstate(True, CS_NO_MESSAGES);
	Relayout(true, t_textx, t_texty);
	if (t_messages)
		setstate(False, CS_NO_MESSAGES);
	layer_redrawall();

	if (textx != t_textx)
		OXTScrollMessagesScrolled(this, textx);
	if (!isdeleted() && texty != t_texty)
		OXTScrollMessagesScrolled(this, texty);
}

void OXTField::UpdateScrollbars()
{
    if (vscrollbar != NULL)
    {
        vscrollbar->setflag(flags & F_3D, F_3D);
        vscrollbar->setflag(flags & F_OPAQUE, F_OPAQUE);
        vscrollbar->setflag(flags & F_DISABLED, F_DISABLED);
    }
    if (hscrollbar != NULL)
    {
        hscrollbar->setflag(flags & F_3D, F_3D);
        hscrollbar->setflag(flags & F_OPAQUE, F_OPAQUE);
        hscrollbar->setflag(flags & F_DISABLED, F_DISABLED);
    }
}

////////////////////////////////////////////////////////////////////////////////

void OXTField::GetAutoTab(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_AUTO_TAB);
}

void OXTField::SetAutoTab(OXTExecContext& ctxt, bool setting)
{
	changeflag(setting, F_AUTO_TAB);
}

void OXTField::GetDontSearch(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_F_DONT_SEARCH);
}

void OXTField::SetDontSearch(OXTExecContext& ctxt, bool setting)
{
	changeflag(setting, F_F_DONT_SEARCH);
}

void OXTField::GetDontWrap(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_DONT_WRAP);
}

void OXTField::SetDontWrap(OXTExecContext& ctxt, bool setting)
{
	bool t_dirty;
	t_dirty = changeflag(setting, F_DONT_WRAP);

	if (flags & (F_LIST_BEHAVIOR | F_VGRID))
		flags |= F_DONT_WRAP;
	
	if (t_dirty)
		Redraw(true, textx, texty);
}

void OXTField::GetFixedHeight(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_FIXED_HEIGHT);
}

void OXTField::SetFixedHeight(OXTExecContext& ctxt, bool setting)
{
	// MW-2012-12-25: [[ Bug ]] Changing the fixedHeight requires a recalculation.
	if (changeflag(setting, F_FIXED_HEIGHT))
		Redraw(true, textx, texty);
}

void OXTField::GetLockText(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_LOCK_TEXT);
}

void OXTField::DoSetInputControl(OXTExecContext& ctxt, Properties which, bool setting)
{
    uint4 tflags = flags;
	bool t_dirty = false;
	
	if (setting != ((tflags & (which == P_LOCK_TEXT ? F_LOCK_TEXT : F_TRAVERSAL_ON)) != False))
	{
		if (setting)
			tflags |= (which == P_LOCK_TEXT ? F_LOCK_TEXT : F_TRAVERSAL_ON);
		else
			tflags &= ~(which == P_LOCK_TEXT ? F_LOCK_TEXT : F_TRAVERSAL_ON);
		t_dirty = true;
	}
    
	if (flags & F_LIST_BEHAVIOR)
	{
		flags |= F_LOCK_TEXT;
		t_dirty = true;
	}
    
	if (t_dirty)
	{
		bool t_was_locked;
		t_was_locked = (flags & F_LOCK_TEXT) != 0;
		flags = tflags;
		if (state & CS_IBEAM)
		{
			state &= ~CS_IBEAM;
			OXTFieldGetHost() -> SetIBeam(getstack(), false);
		}
		if (state & CS_KFOCUSED && !(flags & F_TRAVERSAL_ON))
		{
			unselect(True, True);
			OXTFieldGetHost() -> ClearKeyFocus(getcard());
		}
		
		// MW-2011-09-28: [[ Bug 9610 ]] If the lockText has changed then make sure
		//   keyboard state is in sync.
		if (t_was_locked != (getflag(F_LOCK_TEXT) == True) && getstate(CS_KFOCUSED))
			OXTFieldGetHost() -> SetInputMethod(getstack(), !getflag(F_LOCK_TEXT));
		
		if (vscrollbar != NULL)
			vscrollbar->setflag(False, F_TRAVERSAL_ON);
		if (hscrollbar != NULL)
			hscrollbar->setflag(False, F_TRAVERSAL_ON);
        
		Redraw();
	}
}

void OXTField::SetLockText(OXTExecContext& ctxt, bool setting)
{
    DoSetInputControl(ctxt, P_LOCK_TEXT, setting);
}

void OXTField::SetTraversalOn(OXTExecContext& ctxt, bool setting)
{
    DoSetInputControl(ctxt, P_TRAVERSAL_ON, setting);
}

void OXTField::GetSharedText(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_SHARED_TEXT);
}

void OXTField::SetSharedText(OXTExecContext& ctxt, bool setting)
{
	OXTScrollMessagesWait t_wait;

	if (changeflag(setting, F_SHARED_TEXT) && opened)
	{
        int4 t_oldx = textx;
        int4 t_oldy = texty;
        
		OXTCdata *fptr;
		if (flags & F_SHARED_TEXT)
			fptr = getcarddata(fdata, 0, True);
		else
			fptr = getcarddata(fdata, getcard()->getid(), True);
		OXTParagraph *pgptr = fptr->getparagraphs();
		fdata->setparagraphs(pgptr);
		fdata = fptr;
		fdata->setparagraphs(paragraphs);
		Redraw(true, t_oldx, t_oldy);
	}
}

void OXTField::GetShowLines(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_SHOW_LINES);
}

void OXTField::SetShowLines(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_SHOW_LINES))
		Redraw();
}

void OXTField::GetHGrid(OXTExecContext& ctxt, bool& r_setting)
{
    // AL-2014-03-31: [[ Bug 12070 ]] Get the F_HGRID flag.
	r_setting = getflag(F_HGRID);
}

void OXTField::SetHGrid(OXTExecContext& ctxt, bool setting)
{
	// MW-2012-12-25: [[ Bug ]] Changing the hGrid requires a recalculation.
    // AL-2014-03-31: [[ Bug 12070 ]] Set the F_HGRID flag.
	if (changeflag(setting, F_HGRID))
		Redraw(true, textx, texty);
}

void OXTField::GetVGrid(OXTExecContext& ctxt, bool& r_setting)
{
    // AL-2014-03-31: [[ Bug 12070 ]] Get the F_VGRID flag.
	r_setting = getflag(F_VGRID);
}

void OXTField::SetVGrid(OXTExecContext& ctxt, bool setting)
{
    // AL-2014-03-31: [[ Bug 12070 ]] Set the F_VGRID flag.
	bool t_dirty;
	t_dirty = changeflag(setting, F_VGRID);

	if (flags & F_VGRID)
		flags |= F_DONT_WRAP;

	// MW-2012-12-25: [[ Bug ]] Changing the vGrid requires a recalculation.

	if (t_dirty)
		Redraw(true, textx, texty);
}

void OXTField::GetStyle(OXTExecContext& ctxt, intenum_t& r_style)
{
	if (flags & F_VSCROLLBAR)
		r_style = kOXTFieldStyleScrolling;
	else if (!(flags & F_OPAQUE))
		r_style = kOXTFieldStyleTransparent;
	else if (flags & F_SHADOW)
		r_style = kOXTFieldStyleShadow;
	else if (!(flags & F_SHOW_BORDER))
		r_style = kOXTFieldStyleShowBorder;
	else
		r_style = kOXTFieldStyleRectangle;
}

void OXTField::SetStyle(OXTExecContext& ctxt, intenum_t p_style)
{
	uint4 tflags = flags;

	flags &= ~(F_DISPLAY_STYLE);
    int4 t_oldx = textx;
    int4 t_oldy = texty;
    
	if (p_style == kOXTFieldStyleScrolling)
	{
		Boolean dummy;
		if (!(flags & F_VSCROLLBAR))
			setsbprop(P_VSCROLLBAR, true, textx, texty,
			          scrollbarwidth, hscrollbar, vscrollbar, dummy);
		flags |= F_SHOW_BORDER | F_OPAQUE;
	}
	else
	{
		if (flags & F_HSCROLLBAR)
		{
			discardscrollbar(hscrollbar);
			flags &= ~F_HSCROLLBAR;
		}
		if (flags & F_VSCROLLBAR)
		{
			discardscrollbar(vscrollbar);
			flags &= ~F_VSCROLLBAR;
		}
		switch (p_style)
		{
		case kOXTFieldStyleTransparent:
			flags |= F_3D;
			break;
		case kOXTFieldStyleShadow:
			flags |= F_SHOW_BORDER | F_OPAQUE | F_SHADOW;
			break;
		case kOXTFieldStyleShowBorder:
			flags |= F_OPAQUE;
			break;
		default:
			flags |= F_SHOW_BORDER | F_OPAQUE;
			break;
		}
	}
	if (flags != tflags)
	{
		// MW-2011-09-21: [[ Layers ]] Make sure we recompute the layer attrs since
		//   various props have changed!
		m_layer_attr_changed = true;
		Redraw(true, t_oldx, t_oldy);
	}
}

void OXTField::GetAutoHilite(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = (flags & F_NO_AUTO_HILITE) == 0;
}

void OXTField::SetAutoHilite(OXTExecContext& ctxt, bool setting)
{
	changeflag(setting, F_NO_AUTO_HILITE);
	flags ^= F_NO_AUTO_HILITE;
}

void OXTField::GetAutoArm(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_F_AUTO_ARM);
}

void OXTField::SetAutoArm(OXTExecContext& ctxt, bool setting)
{
	changeflag(setting, F_F_AUTO_ARM);
}

void OXTField::GetFirstIndent(OXTExecContext& ctxt, integer_t& r_indent)
{
	r_indent = indent;
}

void OXTField::SetFirstIndent(OXTExecContext& ctxt, integer_t p_indent)
{
	indent = p_indent;
	// OXT-Beyond: the lines are laid out again, as for every other indent and
	// margin. They kept the breaks that they had, until something else laid
	// them out.
	Rewrap();
}

void OXTField::GetWideMargins(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = leftmargin >= widemargin;
}

void OXTField::SetWideMargins(OXTExecContext& ctxt, bool setting)
{
	if (setting)
	{
		if (leftmargin != widemargin)
		{
			leftmargin = rightmargin = topmargin = bottommargin = widemargin;
			// (OXT-Beyond: with the lines laid out again, see SetFirstIndent)
			Rewrap();
		}
	}
	else
	{
		if (leftmargin != narrowmargin)
		{
			leftmargin = rightmargin = topmargin = bottommargin = narrowmargin;
			Rewrap();
		}
	}
}

void OXTField::GetHScroll(OXTExecContext& ctxt, integer_t& r_scroll)
{
	r_scroll = textx;
}

void OXTField::SetHScroll(OXTExecContext& ctxt, integer_t scroll)
{
	DoSetHScroll(ctxt, textx, scroll);
}

void OXTField::GetVScroll(OXTExecContext& ctxt, integer_t& r_scroll)
{
	r_scroll = texty;
}

void OXTField::SetVScroll(OXTExecContext& ctxt, integer_t scroll)
{
	DoSetVScroll(ctxt, texty, scroll);
}

void OXTField::GetHScrollbar(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_HSCROLLBAR);
}

void OXTField::SetHScrollbar(OXTExecContext& ctxt, bool setting)
{
    if (changeflag(setting, F_HSCROLLBAR))
	{
        
		DoSetHScrollbar(ctxt, hscrollbar, scrollbarwidth);
		Redraw();
	}
}

void OXTField::GetVScrollbar(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_VSCROLLBAR);
}

void OXTField::SetVScrollbar(OXTExecContext& ctxt, bool setting)
{
    if (changeflag(setting, F_VSCROLLBAR))
	{	
		DoSetVScrollbar(ctxt, vscrollbar, scrollbarwidth);
		Redraw(true, textx, texty);
	}
}

void OXTField::GetScrollbarWidth(OXTExecContext& ctxt, uinteger_t& r_width)
{
	r_width = scrollbarwidth;
}

void OXTField::SetScrollbarWidth(OXTExecContext& ctxt, uinteger_t p_width)
{
	if (scrollbarwidth != p_width)
	{
		DoSetScrollbarWidth(ctxt, scrollbarwidth, p_width);
		Redraw(true, textx, texty);
	}
}

void OXTField::GetFormattedWidth(OXTExecContext& ctxt, integer_t& r_width)
{
	if (opened)
	{
		uint2 fwidth = getfwidth();
		r_width = gettextwidth() + rect.width - fwidth + leftmargin + rightmargin
		          + (flags & F_VSCROLLBAR ? (flags & F_DONT_WRAP ? 0 : -vscrollbar->getrect().width) : 0);
	}
	else
		r_width = 0;
}

void OXTField::GetFormattedHeight(OXTExecContext& ctxt, integer_t& r_height)
{
	if (opened)
	{
        // It seems that in all other locations that use TEXT_Y_OFFSET when
        // calculating field heights, it is used 2*, presumably because it is
        // being applied to both the top and bottom margins.
        //
        // The meaning of topmargin and bottommargin aren't exactly clear for
        // fields - testing suggests that bottommargin is ignored entirely
        // except when calculating formatted heights and similar while topmargin
        // is obeyed... except that text may protrude by up to TEXT_Y_OFFSET
        // pixels into the margin.
        //
        r_height = textheight + rect.height - getfheight()
		          + topmargin + bottommargin - 2*TEXT_Y_OFFSET;
	}
	else
		r_height = 0;
}

void OXTField::GetListBehavior(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_LIST_BEHAVIOR);
}

void OXTField::SetListBehavior(OXTExecContext& ctxt, bool setting)
{
	// OXT-Beyond: when it takes the hilites away, they are drawn anew here. That
	// was left to the change of the flag, and a field that had it set to that
	// already went on showing them.
	if (opened)
		clearhilites();
	if (changeflag(setting, F_LIST_BEHAVIOR))
	{
		if (flags & F_LIST_BEHAVIOR)
			flags |= F_DONT_WRAP | F_LOCK_TEXT;
		else
			if (state & CS_KFOCUSED)
				OXTscreen->addtimer(this, OXTM_internal, OXTInterfaceRateSettings() . blink_rate);
		Redraw(true, textx, texty);
	}
}

void OXTField::GetMultipleHilites(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_MULTIPLE_HILITES);
}

void OXTField::SetMultipleHilites(OXTExecContext& ctxt, bool setting)
{
	changeflag(setting, F_MULTIPLE_HILITES);
}

void OXTField::GetNoncontiguousHilites(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_NONCONTIGUOUS_HILITES);
}

void OXTField::SetNoncontiguousHilites(OXTExecContext& ctxt, bool setting)
{
	changeflag(setting, F_NONCONTIGUOUS_HILITES);
}

void OXTField::GetText(OXTExecContext& ctxt, uint32_t part, OXTStringRef& r_text)
{
	if (exportastext(part, 0, INT32_MAX, r_text))
		return;

	ctxt . Throw();
}

void OXTField::SetText(OXTExecContext& ctxt, uint32_t part, OXTStringRef p_text)
{
    // SN-2014-07-24: [[ Bug 12948 ]]  Fix for the horrendous slow-down:
    //  P_TEXT property for a field should call settext, not setpartialtext (avoid text formatting)
    if (settext(part, p_text, False) != ES_NORMAL)
        ctxt . Throw();
}

void OXTField::GetUnicodeText(OXTExecContext& ctxt, uint32_t part, OXTDataRef& r_text)
{
	OXTAutoStringRef t_text;
	if (exportastext(part, 0, INT32_MAX, &t_text))
		if (OXTStringEncode(*t_text, kOXTStringEncodingUTF16, false, r_text))
			return;
	
	ctxt . Throw();
}

void OXTField::SetUnicodeText(OXTExecContext& ctxt, uint32_t part, OXTDataRef p_text)
{
	OXTAutoStringRef t_string;
	if (OXTStringDecode(p_text, kOXTStringEncodingUTF16, false, &t_string))
	{
		SetText(ctxt, part, *t_string);
		return;
	}
	
	ctxt . Throw();
}

void OXTField::GetHtmlText(OXTExecContext& ctxt, uint32_t part, OXTValueRef& r_text)
{
	if (exportashtmltext(part, 0, INT32_MAX, false, (OXTDataRef&)r_text))
		return;

	ctxt . Throw();
}

void OXTField::SetHtmlText(OXTExecContext& ctxt, uint32_t part, OXTValueRef p_text)
{
	if (sethtml(part, p_text) != ES_NORMAL)
		ctxt . Throw();
}

void OXTField::GetEffectiveHtmlText(OXTExecContext& ctxt, uint32_t part, OXTValueRef& r_text)
{
	if (exportashtmltext(part, 0, INT32_MAX, true, (OXTDataRef&)r_text))
		return;

	ctxt . Throw();
}

void OXTField::GetRtfText(OXTExecContext& ctxt, uint32_t part, OXTStringRef& r_text)
{
	if (exportasrtftext(part, 0, INT32_MAX, r_text))
		return;

	ctxt . Throw();
}

void OXTField::SetRtfText(OXTExecContext& ctxt, uint32_t part, OXTStringRef p_text)
{
	if (setrtf(part, p_text) != ES_NORMAL)
		ctxt . Throw();
}

// OXT-Beyond: the markdownText, from HyperXTalk (Emily-Elizabeth Howard,
//   commit 6d114085), called from OXTChunk::getsetmarkdowntext (chunk.cpp)
void OXTField::GetMarkdownText(OXTExecContext& ctxt, uint32_t part, OXTStringRef& r_text)
{
	if (exportasmarkdowntext(part, 0, INT32_MAX, r_text))
		return;

	ctxt . Throw();
}

void OXTField::SetMarkdownText(OXTExecContext& ctxt, uint32_t part, OXTStringRef p_text)
{
	if (setmarkdown(part, p_text) != ES_NORMAL)
		ctxt . Throw();
}

void OXTField::GetStyledText(OXTExecContext& ctxt, uint32_t part, OXTArrayRef& r_array)
{
	if (exportasstyledtext(part, 0, INT32_MAX, false, false, r_array))
		return;

	ctxt . Throw();
}

void OXTField::SetStyledText(OXTExecContext& ctxt, uint32_t part, OXTArrayRef p_array)
{
	if (setstyledtext(part, p_array) != ES_NORMAL)
		ctxt . Throw();
}

void OXTField::GetEffectiveStyledText(OXTExecContext& ctxt, uint32_t part, OXTArrayRef& r_array)
{
	if (exportasstyledtext(part, 0, INT32_MAX, false, true, r_array))
		return;

	ctxt . Throw();
}

void OXTField::GetFormattedStyledText(OXTExecContext& ctxt, uint32_t part, OXTArrayRef& r_array)
{
	if (exportasstyledtext(part, 0, INT32_MAX, true, false, r_array))
		return;

	ctxt . Throw();
}

void OXTField::GetEffectiveFormattedStyledText(OXTExecContext& ctxt, uint32_t part, OXTArrayRef& r_array)
{
	if (exportasstyledtext(part, 0, INT32_MAX, true, true, r_array))
		return;

	ctxt . Throw();
}

void OXTField::GetPlainText(OXTExecContext& ctxt, uint32_t part, OXTStringRef& r_string)
{
	if (exportasplaintext(part, 0, INT32_MAX, r_string))
		return;

	ctxt . Throw();
}

void OXTField::GetUnicodePlainText(OXTExecContext& ctxt, uint32_t part, OXTDataRef& r_string)
{
	OXTAutoStringRef t_string;
	GetPlainText(ctxt, part, &t_string);
	if (ctxt . HasError())
		return;
	
	if (OXTStringEncode(*t_string, kOXTStringEncodingUTF16, false, r_string))
		return;
	
	ctxt . Throw();
}

void OXTField::GetFormattedText(OXTExecContext& ctxt, uint32_t part, OXTStringRef& r_string)
{
	if (exportasformattedtext(part, 0, INT32_MAX, r_string))
		return;

	ctxt . Throw();
}

void OXTField::SetFormattedText(OXTExecContext& ctxt, uint32_t part, OXTStringRef p_string)
{
    int4 t_oldx = textx;
    int4 t_oldy = texty;
	if (settext(part, p_string, True) != ES_NORMAL)
		ctxt . Throw();
	Redraw(true, t_oldx, t_oldy);
}

void OXTField::GetUnicodeFormattedText(OXTExecContext& ctxt, uint32_t part, OXTDataRef& r_string)
{
	OXTAutoStringRef t_string;
	GetFormattedText(ctxt, part, &t_string);
	if (ctxt . HasError())
		return;
	
	if (OXTStringEncode(*t_string, kOXTStringEncodingUTF16, false, r_string))
		return;
	
	ctxt . Throw();
}

void OXTField::SetUnicodeFormattedText(OXTExecContext& ctxt, uint32_t part, OXTDataRef p_string)
{
	OXTAutoStringRef t_text;
	if (OXTStringDecode(p_string, kOXTStringEncodingUTF16, false, &t_text))
	{
		SetFormattedText(ctxt, part, *t_text);
		return;
	}

	ctxt . Throw();
}

void OXTField::GetLabel(OXTExecContext& ctxt, OXTStringRef& r_string)
{
	r_string = OXTValueRetain(label);
}

void OXTField::SetLabel(OXTExecContext& ctxt, OXTStringRef p_string)
{
	OXTValueAssign(label, p_string);
}

void OXTField::GetToggleHilite(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_TOGGLE_HILITE);
}

void OXTField::SetToggleHilite(OXTExecContext& ctxt, bool setting)
{
	changeflag(setting, F_TOGGLE_HILITE);
}

void OXTField::GetThreeDHilite(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_3D_HILITE);
}

void OXTField::SetThreeDHilite(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_3D_HILITE))
		Redraw();
}

void OXTField::GetEncoding(OXTExecContext& ctxt, uint32_t part, intenum_t& r_encoding)
{
    OXTParagraph *pgptr = paragraphs;
    intenum_t t_encoding, t_next;

    // The templateField has none: what a field without text gives
    if (pgptr == nil)
    {
        r_encoding = 1; // unicode
        return;
    }
    
    pgptr -> GetEncoding(ctxt, t_encoding);
    pgptr = pgptr -> next();
    
    while (pgptr != paragraphs)
    {
        pgptr -> GetEncoding(ctxt, t_next);
        if (t_next != t_encoding)
        {
            r_encoding = 2; // mixed
            return;
        }
        pgptr = pgptr -> next();
    }
    r_encoding = t_encoding;
}

void OXTField::SetCursorMovement(OXTExecContext& ctxt, intenum_t p_movement)
{
    cursor_movement = (OXTInterfaceFieldCursorMovement)p_movement;
}

void OXTField::GetCursorMovement(OXTExecContext& ctxt, intenum_t &r_movement)
{
    r_movement = intenum_t(cursor_movement);
}

void OXTField::SetTextDirection(OXTExecContext& ctxt, intenum_t p_direction)
{
    text_direction = (OXTTextDirection)p_direction;
    
    // AL-2014-16-07: [[ Bug 12814 ]] Redraw after setting text direction
    Redraw(true);
}

void OXTField::GetTextDirection(OXTExecContext& ctxt, intenum_t &r_direction)
{
    r_direction = intenum_t(text_direction);
}

void OXTField::GetTextAlign(OXTExecContext& ctxt, intenum_t*& r_align)
{
	intenum_t align;
	align = (intenum_t)(flags & F_ALIGNMENT);
	*r_align = align;
}

void OXTField::SetTextAlign(OXTExecContext& ctxt, intenum_t* align)
{
	flags &= ~F_ALIGNMENT;
	if (align == nil)
		flags |= F_ALIGN_LEFT;
	else
		flags |= *align;
    
	Redraw(true);
}

void OXTField::GetEffectiveTextAlign(OXTExecContext& ctxt, intenum_t& r_align)
{
	r_align = (flags & F_ALIGNMENT);
}

////////////////////////////////////////////////////////////////////////////////////////

void OXTField::GetHilitedLines(OXTExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_lines)
{
	if (!opened || !(flags & F_LIST_BEHAVIOR))
    {
        r_count = 0;
		return;
    }
    
	uint4 line = 0;
	OXTParagraph *pgptr = paragraphs;

    OXTAutoArray<uinteger_t> t_lines;
	do
	{
		line++;
		if (pgptr->gethilite())
            OXTOrTellScript(t_lines . Push(line));
		pgptr = pgptr->next();
	}
	while (pgptr != paragraphs);
    
    t_lines . Take(r_lines, r_count);
}

void OXTField::SetHilitedLines(OXTExecContext& ctxt, uindex_t p_count, uinteger_t* p_lines)
{
    if (!opened)
        return;
    if (flags & F_LIST_BEHAVIOR)
        sethilitedlines(p_lines, p_count, True);
    
    // MW-2011-08-18: [[ Layers ]] Just redraw the content (we don't need a recompute).
    OXTControl::Redraw();
}

void OXTField::GetFlaggedRanges(OXTExecContext& ctxt, uint32_t p_part, OXTInterfaceFieldRanges& r_ranges)
{
    if (flags & F_SHARED_TEXT)
		p_part = 0;
    GetFlaggedRangesOfCharChunk(ctxt, p_part, 0, INDEX_MAX, r_ranges);
}

void OXTField::SetFlaggedRanges(OXTExecContext& ctxt, uint32_t p_part, const OXTInterfaceFieldRanges& p_ranges)
{
    // MW-2012-02-08: [[ FlaggedField ]] Special case the 'flaggedRanges' property.
    int4 si, ei;
    si = 0;
    ei = INT32_MAX;
    
    if (flags & F_SHARED_TEXT)
		p_part = 0;
    
    // First ensure the flagged property is false along the whole range.   
    SetFlaggedOfCharChunk(ctxt, p_part, si, ei, false);
    // All remaining ranges will have flagged set to true.    
    for (uindex_t i = 0; i < p_ranges . count && !ctxt . HasError(); i++)
    {
        // (Each range can need two runs of text of its own)
        if (!OXTMemoryHasRoom())
        {
            ctxt . Throw();
            return;
        }

        // MW-2012-02-24: [[ FieldChars ]] Convert char indices to field indices.
        findex_t t_range_start, t_range_end;
        t_range_start = si;
        t_range_end = ei;
        resolvechars(p_part, t_range_start, t_range_end, p_ranges . ranges[i] . start - 1, p_ranges . ranges[i] . end - p_ranges . ranges[i] . start + 1);
        
        // MW-2012-03-23: [[ Bug 10118 ]] Both range_start and range_end are already
        //   offset from the start of the field.
        t_range_start = OXTU_max(si, t_range_start);
        t_range_end = OXTU_min(ei, t_range_end);

        // OXT-Beyond: a range that ends before it starts ("5,2") has no chars. It
        //   crashed the engine.
        if (t_range_start < t_range_end)
            SetFlaggedOfCharChunk(ctxt, p_part, t_range_start, t_range_end, true);
    }
}

void OXTInterfaceTabStopsParse(OXTExecContext& ctxt, bool p_is_relative, uinteger_t* p_tabs, uindex_t p_tab_count, uint2*& r_new_stops, uindex_t& r_new_stop_count)
{
    OXTAutoArray<uint2> t_new_tabs;
    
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
            t_previous_tab_stop = uint2(p_tabs[i] + t_previous_tab_stop);
        }
        else
        {
            // AL-2014-09-10: [[ Bug 13375 ]] Only reset the previous tab stop if this 
            //  non-relative tab stop was successfully placed at the specified location
            t_previous_tab_stop = p_tabs[i];
        }
        if (!t_new_tabs . Push(t_previous_tab_stop))
        {
            ctxt . Throw();
            return;
        }
    }
    
    t_new_tabs . Take(r_new_stops, r_new_stop_count);
}

void OXTField::DoSetTabStops(OXTExecContext& ctxt, bool is_relative, uindex_t p_count, uinteger_t *p_tabs)
{
    int4 t_oldx = textx;
    int4 t_oldy = texty;
    
    uint2 *t_new_tabs = nil;
    uindex_t t_count = 0;
    
    OXTInterfaceTabStopsParse(ctxt, is_relative, p_tabs, p_count, t_new_tabs, t_count);
    
    // OXT-Beyond: the tab stops are C heap memory (OXTAutoArray made these),
    //   so they are freed with OXTMemoryDeleteArray, not delete.
    OXTMemoryDeleteArray(tabs);
    
    if (t_new_tabs != nil)
    {
        tabs = t_new_tabs;
        ntabs = t_count;
        flags |= F_TABS;
    }
    else
    {
        tabs = nil;
        ntabs = 0;
        flags &= ~F_TABS;
    }
    
    Redraw(true, t_oldx, t_oldy);
}

void OXTField::SetTabStops(OXTExecContext& ctxt, uindex_t p_count, uinteger_t *p_tabs)
{
    DoSetTabStops(ctxt, false, p_count, p_tabs);
}

void OXTField::GetTabStops(OXTExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_tabs)
{
    OXTAutoArray<uinteger_t> t_tabs;
    
    for (uindex_t i = 0; i < ntabs; i++)
        OXTOrTellScript(t_tabs . Push(tabs[i]));

    t_tabs . Take(r_tabs, r_count);
}

void OXTField::SetTabWidths(OXTExecContext& ctxt, uindex_t p_count, uinteger_t *p_tabs)
{
    DoSetTabStops(ctxt, true, p_count, p_tabs);
}

void OXTField::GetTabWidths(OXTExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_tabs)
{
    OXTAutoArray<uinteger_t> t_tabs;
    uinteger_t t_previous_tab;
    t_previous_tab = 0;
    
    for (uindex_t i = 0; i < ntabs; i++)
    {
        OXTOrTellScript(t_tabs . Push(tabs[i] - t_previous_tab));
        t_previous_tab = tabs[i];
    }
    
    t_tabs . Take(r_tabs, r_count);
}

void OXTField::SetTabAlignments(OXTExecContext& ctxt, const OXTInterfaceFieldTabAlignments& t_alignments)
{
    intenum_t *t_new_alignments = nullptr;
    if (!OXTMemoryAllocateCopy(t_alignments.m_alignments, t_alignments.m_count * sizeof(intenum_t), t_new_alignments))
    {
        ctxt . Throw();
        return;
    }
    OXTMemoryDelete(alignments);
    alignments = t_new_alignments;
    nalignments = t_alignments.m_count;
    
    Redraw(true);
}

void OXTField::GetTabAlignments(OXTExecContext& ctxt, OXTInterfaceFieldTabAlignments& r_alignments)
{
    if (!OXTMemoryAllocateCopy(alignments, nalignments * sizeof(intenum_t), r_alignments.m_alignments))
    {
        ctxt . Throw();
        return;
    }
    r_alignments.m_count = nalignments;
}

void OXTField::GetPageHeights(OXTExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_heights)
{
    OXTAutoArray<uinteger_t> t_heights;
    if (opened)
    {
        OXTParagraph *pgptr = paragraphs;
        uint2 height = getfheight();
        uint2 theight = height;
        OXTLine *lastline = nil;
        uint2 j = 0;
        while (true)
        {
            OXTLine *oldlast = lastline;
            bool t_page_is_new = theight == height;
            if (!pgptr->pageheight(fixedheight, theight, lastline))
            {
                if (theight == height)
                {
                    OXTOrTellScript(t_heights . Push(pgptr->getheight(fixedheight)));
                    lastline = nil;
                }
                else if (t_page_is_new && lastline == (oldlast != nil ? oldlast : pgptr->getlines()))
                {
                    // OXT-Beyond: no page has room for the line and the space above its paragraph.
                    //   It was tried on one new page after another, until there was no memory left.
                    //   All that is left of the paragraph is on this one.
                    uint4 t_rest, t_length;
                    pgptr->pagerest(fixedheight, oldlast, t_rest, t_length);
                    t_heights . Push(t_rest);
                    theight = height;
                    lastline = nil;
                }
                else
                {
                    OXTOrTellScript(t_heights . Push(height - theight));
                    theight = height;
                    if (oldlast == nil || lastline != nil)
                        continue;
                }
            }
            pgptr = pgptr->next();
            if (pgptr == paragraphs)
                break;
            
            // SN-2015-01-12: [[ Bug 14305 ]] j should count how many times we passed through the loop.
            ++j;
        }
        if (theight != height)
        {
            // SN-2014-09-17: [[ Bug 13462 ]] If no break has been found, we return the height of the field
            if (j)
                OXTOrTellScript(t_heights . Push(height - theight));
            else
                OXTOrTellScript(t_heights . Push(height));
        }
    }
    
    t_heights . Take(r_heights, r_count);
}

void OXTField::GetPageRanges(OXTExecContext& ctxt, OXTInterfaceFieldRanges& r_ranges)
{
    OXTAutoArray<OXTInterfaceFieldRange> t_ranges;
    if (opened)
    {
        OXTParagraph *pgptr = paragraphs;
        uint2 height = getfheight();
        uint2 theight = height;
        // MW-2014-04-11: [[ Bug 12182 ]] Make sure we use uint4 for field indices.
        uint4 tstart = 1;
        uint4 tend = 0;
        OXTLine *lastline = NULL;
        while (True)
        {
            OXTInterfaceFieldRange t_range;
            OXTLine *oldlast = lastline;
            bool t_page_is_new = theight == height;
            if (!pgptr->pagerange(fixedheight, theight, tend, lastline))
            {
                // OXT-Beyond: no page has room for the line and the space above its paragraph
                //   (as in GetPageHeights). All that is left of the paragraph is on this one.
                if (theight != height && t_page_is_new && lastline == (oldlast != nil ? oldlast : pgptr->getlines()))
                {
                    uint4 t_rest, t_length;
                    pgptr->pagerest(fixedheight, oldlast, t_rest, t_length);
                    tend += t_length + 1;
                    theight = height;
                }

                t_range . start = tstart;
                t_range . end = tend;
                OXTOrTellScript(t_ranges . Push(t_range));
                tstart = tend + 1;
                if (theight == height)
                    lastline = NULL;
                else
                {
                    theight = height;
                    if (oldlast == NULL || lastline != NULL)
                        continue;
                }
            }
            else
                tend += 1;
            
            pgptr = pgptr->next();
            if (pgptr == paragraphs)
                break;
        }
        if (theight != height) {
            OXTInterfaceFieldRange t_range;
            t_range . start = tstart;
            t_range . end = tend;
            OXTOrTellScript(t_ranges . Push(t_range));
        }
    }
    t_ranges . Take(r_ranges . ranges, r_ranges . count);
}
////////////////////////////////////////////////////////////////////////////////////////

void OXTField::SetShadow(OXTExecContext& ctxt, const OXTInterfaceShadow& p_shadow)
{
    OXTControl::SetShadow(ctxt, p_shadow);
    // (OXT-Beyond: the scrollbars are beside the shadow)
    setsbrects();
    Redraw(true, textx, texty);
}

// OXT-Beyond: a wider shadow leaves less room for the text and the scrollbars. They
// stayed as they were until the field was opened again.
void OXTField::SetShadowOffset(OXTExecContext& ctxt, integer_t p_offset)
{
    OXTControl::SetShadowOffset(ctxt, p_offset);
    setsbrects();
    Rewrap();
}

void OXTField::SetShowBorder(OXTExecContext& ctxt, bool setting)
{
    OXTControl::SetShowBorder(ctxt, setting);
    Redraw(true, textx, texty);
}


void OXTField::SetTextHeight(OXTExecContext& ctxt, uinteger_t* height)
{
    OXTObject::SetTextHeight(ctxt, height);
    Redraw(true, textx, texty);
}


void OXTField::SetTextFont(OXTExecContext& ctxt, OXTStringRef font)
{
    OXTObject::SetTextFont(ctxt, font);
    Redraw(true, textx, texty);
}


void OXTField::SetTextSize(OXTExecContext& ctxt, uinteger_t* size)
{
    OXTObject::SetTextSize(ctxt, size);
    Redraw(true, textx, texty);
}


void OXTField::SetTextStyle(OXTExecContext& ctxt, const OXTInterfaceTextStyle& p_style)
{
    OXTObject::SetTextStyle(ctxt, p_style);
    Redraw(true, textx, texty);
}


void OXTField::SetBorderWidth(OXTExecContext& ctxt, uinteger_t width)
{
    OXTObject::SetBorderWidth(ctxt, width);

    // OXT-Beyond: the scrollbars lie inside the border. They stayed where they
    //   were, over the border or away from it, until the field was opened again.
    if (opened)
        setsbrects();

    Redraw(true, textx, texty);
}


void OXTField::Set3D(OXTExecContext& ctxt, bool setting)
{
    OXTObject::Set3D(ctxt, setting);
    UpdateScrollbars();
    Redraw(true, textx, texty);
}


void OXTField::SetOpaque(OXTExecContext& ctxt, bool setting)
{
    OXTControl::SetOpaque(ctxt, setting);
    Redraw(true, textx, texty);
}


void OXTField::SetEnabled(OXTExecContext& ctxt, uint32_t part, bool setting)
{
    OXTObject::SetEnabled(ctxt, part, setting);
    UpdateScrollbars();
    Redraw(true, textx, texty);
}


void OXTField::SetDisabled(OXTExecContext& ctxt, uint32_t part, bool setting)
{
    OXTObject::SetDisabled(ctxt, part, setting);
    UpdateScrollbars();
    Redraw(true, textx, texty);
}

void OXTField::SetLeftMargin(OXTExecContext& ctxt, integer_t p_margin)
{
    OXTControl::SetLeftMargin(ctxt, p_margin);
    Redraw(true, textx, texty);
}

void OXTField::SetRightMargin(OXTExecContext& ctxt, integer_t p_margin)
{
    OXTControl::SetRightMargin(ctxt, p_margin);
    Redraw(true, textx, texty);
}

void OXTField::SetTopMargin(OXTExecContext& ctxt, integer_t p_margin)
{
    OXTControl::SetTopMargin(ctxt, p_margin);
    Redraw(true, textx, texty);
}

void OXTField::SetBottomMargin(OXTExecContext& ctxt, integer_t p_margin)
{
    OXTControl::SetBottomMargin(ctxt, p_margin);
    Redraw(true, textx, texty);
}

void OXTField::SetMargins(OXTExecContext& ctxt, const OXTInterfaceMargins& p_margins)
{
    OXTControl::SetMargins(ctxt, p_margins);
    Redraw(true, textx, texty);
}

void OXTField::SetWidth(OXTExecContext& ctxt, uinteger_t value)
{
    OXTObject::SetWidth(ctxt, value);
    Redraw(true, textx, texty);
}

void OXTField::SetHeight(OXTExecContext& ctxt, uinteger_t value)
{
    OXTObject::SetHeight(ctxt, value);
    Redraw(true, textx, texty);
}

void OXTField::SetEffectiveWidth(OXTExecContext& ctxt, uinteger_t value)
{
    OXTObject::SetEffectiveWidth(ctxt, value);
    Redraw(true, textx, texty);
}

void OXTField::SetEffectiveHeight(OXTExecContext& ctxt, uinteger_t value)
{
    OXTObject::SetEffectiveHeight(ctxt, value);
    Redraw(true, textx, texty);
}

void OXTField::SetRectangle(OXTExecContext& ctxt, OXTRectangle p_rect)
{
    OXTObject::SetRectangle(ctxt, p_rect);
    Redraw(true, textx, texty);
}

void OXTField::SetEffectiveRectangle(OXTExecContext& ctxt, OXTRectangle p_rect)
{
    OXTObject::SetEffectiveRectangle(ctxt, p_rect);
    Redraw(true, textx, texty);
}

void OXTField::GetKeyboardType(OXTExecContext& ctxt, intenum_t& r_type)
{
    r_type = static_cast<intenum_t>(keyboard_type);
}

void OXTField::SetKeyboardType(OXTExecContext& ctxt, intenum_t p_type)
{
    keyboard_type = static_cast<OXTInterfaceKeyboardType>(p_type);
}

void OXTField::GetReturnKeyType(OXTExecContext& ctxt, intenum_t& r_type)
{
    r_type = static_cast<intenum_t>(return_key_type);
}

void OXTField::SetReturnKeyType(OXTExecContext& ctxt, intenum_t p_type)
{
    return_key_type = static_cast<OXTInterfaceReturnKeyType>(p_type);
}
