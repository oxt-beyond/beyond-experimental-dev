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

#include "globals.h"
#include "interface-settings.h"
#include "object.h"
#include "stack.h"
#include "cdata.h"
#include "objptr.h"
#include "field.h"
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
#include "mode.h"
#include "scrolbar.h"
#include "paragraf.h"

#include "exec-interface.h"

////////////////////////////////////////////////////////////////////////////////

MCPropertyInfo MCField::kProperties[] =
{
	DEFINE_RW_OBJ_PROPERTY(P_AUTO_TAB, Bool, MCField, AutoTab)
	DEFINE_RW_OBJ_PROPERTY(P_DONT_SEARCH, Bool, MCField, DontSearch)
	DEFINE_RW_OBJ_PROPERTY(P_DONT_WRAP, Bool, MCField, DontWrap)
	DEFINE_RW_OBJ_PROPERTY(P_FIXED_HEIGHT, Bool, MCField, FixedHeight)
	DEFINE_RW_OBJ_PROPERTY(P_LOCK_TEXT, Bool, MCField, LockText)
	DEFINE_RW_OBJ_PROPERTY(P_SHARED_TEXT, Bool, MCField, SharedText)
	DEFINE_RW_OBJ_PROPERTY(P_SHOW_LINES, Bool, MCField, ShowLines)
	DEFINE_RW_OBJ_PROPERTY(P_HGRID, Bool, MCField, HGrid)
	DEFINE_RW_OBJ_PROPERTY(P_VGRID, Bool, MCField, VGrid)
	DEFINE_RW_OBJ_ENUM_PROPERTY(P_STYLE, InterfaceFieldStyle, MCField, Style)
	DEFINE_RW_OBJ_PROPERTY(P_AUTO_HILITE, Bool, MCField, AutoHilite)
	DEFINE_RW_OBJ_PROPERTY(P_AUTO_ARM, Bool, MCField, AutoArm)
	DEFINE_RW_OBJ_PROPERTY(P_FIRST_INDENT, Int16, MCField, FirstIndent)
	DEFINE_RW_OBJ_PROPERTY(P_WIDE_MARGINS, Bool, MCField, WideMargins)
	DEFINE_RW_OBJ_PROPERTY(P_HSCROLL, Int32, MCField, HScroll)
	DEFINE_RW_OBJ_PROPERTY(P_VSCROLL, Int32, MCField, VScroll)
	DEFINE_RW_OBJ_PROPERTY(P_HSCROLLBAR, Bool, MCField, HScrollbar)
	DEFINE_RW_OBJ_PROPERTY(P_VSCROLLBAR, Bool, MCField, VScrollbar)
	DEFINE_RW_OBJ_PROPERTY(P_SCROLLBAR_WIDTH, UInt16, MCField, ScrollbarWidth)
	DEFINE_RO_OBJ_PROPERTY(P_FORMATTED_WIDTH, Int16, MCField, FormattedWidth)
	DEFINE_RO_OBJ_PROPERTY(P_FORMATTED_HEIGHT, Int16, MCField, FormattedHeight)
	DEFINE_RW_OBJ_PROPERTY(P_LIST_BEHAVIOR, Bool, MCField, ListBehavior)
	DEFINE_RW_OBJ_PROPERTY(P_MULTIPLE_HILITES, Bool, MCField, MultipleHilites)
	DEFINE_RW_OBJ_PROPERTY(P_NONCONTIGUOUS_HILITES, Bool, MCField, NoncontiguousHilites)
    DEFINE_RW_OBJ_ENUM_PROPERTY(P_CURSORMOVEMENT, InterfaceFieldCursorMovement, MCField, CursorMovement)
    DEFINE_RW_OBJ_ENUM_PROPERTY(P_TEXTDIRECTION, InterfaceTextDirection, MCField, TextDirection)
	DEFINE_RW_OBJ_PART_PROPERTY(P_TEXT, String, MCField, Text)
	DEFINE_RW_OBJ_PART_PROPERTY(P_UNICODE_TEXT, BinaryString, MCField, UnicodeText)
	DEFINE_RW_OBJ_PART_NON_EFFECTIVE_PROPERTY(P_HTML_TEXT, Any, MCField, HtmlText)
	DEFINE_RO_OBJ_PART_EFFECTIVE_PROPERTY(P_HTML_TEXT, Any, MCField, HtmlText)
	DEFINE_RW_OBJ_PART_PROPERTY(P_RTF_TEXT, String, MCField, RtfText)
	DEFINE_RW_OBJ_PART_NON_EFFECTIVE_PROPERTY(P_STYLED_TEXT, Array, MCField, StyledText)
	DEFINE_RO_OBJ_PART_EFFECTIVE_PROPERTY(P_STYLED_TEXT, Array, MCField, StyledText)
	DEFINE_RO_OBJ_PART_NON_EFFECTIVE_PROPERTY(P_FORMATTED_STYLED_TEXT, Array, MCField, FormattedStyledText)
	DEFINE_RO_OBJ_PART_EFFECTIVE_PROPERTY(P_FORMATTED_STYLED_TEXT, Array, MCField, FormattedStyledText)
	DEFINE_RO_OBJ_PART_PROPERTY(P_PLAIN_TEXT, String, MCField, PlainText)
	DEFINE_RO_OBJ_PART_PROPERTY(P_UNICODE_PLAIN_TEXT, BinaryString, MCField, UnicodePlainText)
	DEFINE_RW_OBJ_PART_PROPERTY(P_FORMATTED_TEXT, String, MCField, FormattedText)
	DEFINE_RW_OBJ_PART_PROPERTY(P_UNICODE_FORMATTED_TEXT, BinaryString, MCField, UnicodeFormattedText)
	DEFINE_RW_OBJ_PROPERTY(P_LABEL, String, MCField, Label)
	DEFINE_RW_OBJ_PROPERTY(P_TOGGLE_HILITE, Bool, MCField, ToggleHilite)
	DEFINE_RW_OBJ_PROPERTY(P_3D_HILITE, Bool, MCField, ThreeDHilite)
	DEFINE_RO_OBJ_PART_ENUM_PROPERTY(P_ENCODING, InterfaceEncoding, MCField, Encoding)
	DEFINE_RW_OBJ_LIST_PROPERTY(P_HILITED_LINES, ItemsOfLooseUInt, MCField, HilitedLines)
    DEFINE_RW_OBJ_PART_CUSTOM_PROPERTY(P_FLAGGED_RANGES, InterfaceFieldRanges, MCField, FlaggedRanges)
    DEFINE_RW_OBJ_LIST_PROPERTY(P_TAB_STOPS, ItemsOfLooseUInt, MCField, TabStops)
    DEFINE_RW_OBJ_CUSTOM_PROPERTY(P_TAB_ALIGN, InterfaceFieldTabAlignments, MCField, TabAlignments)
    DEFINE_RW_OBJ_LIST_PROPERTY(P_TAB_WIDTHS, ItemsOfLooseUInt, MCField, TabWidths)
    DEFINE_RO_OBJ_LIST_PROPERTY(P_PAGE_HEIGHTS, LinesOfLooseUInt, MCField, PageHeights)
    DEFINE_RO_OBJ_CUSTOM_PROPERTY(P_PAGE_RANGES, InterfaceFieldRanges, MCField, PageRanges)
    
    DEFINE_RW_OBJ_ENUM_PROPERTY(P_KEYBOARD_TYPE, InterfaceKeyboardType, MCField, KeyboardType)
    DEFINE_RW_OBJ_ENUM_PROPERTY(P_RETURN_KEY_TYPE, InterfaceReturnKeyType, MCField, ReturnKeyType)

    DEFINE_RW_OBJ_NON_EFFECTIVE_OPTIONAL_ENUM_PROPERTY(P_TEXT_ALIGN, InterfaceTextAlign, MCField, TextAlign)
	DEFINE_RO_OBJ_EFFECTIVE_ENUM_PROPERTY(P_TEXT_ALIGN, InterfaceTextAlign, MCField, TextAlign)
    
	DEFINE_RW_OBJ_CHAR_CHUNK_PROPERTY(P_TEXT, String, MCField, Text)
	DEFINE_RW_OBJ_CHAR_CHUNK_PROPERTY(P_UNICODE_TEXT, BinaryString, MCField, UnicodeText)
	DEFINE_RO_OBJ_CHAR_CHUNK_PROPERTY(P_PLAIN_TEXT, String, MCField, PlainText)
	DEFINE_RO_OBJ_CHAR_CHUNK_PROPERTY(P_UNICODE_PLAIN_TEXT, BinaryString, MCField, UnicodePlainText)
	DEFINE_RO_OBJ_CHAR_CHUNK_PROPERTY(P_FORMATTED_TEXT, String, MCField, FormattedText)
	DEFINE_RO_OBJ_CHAR_CHUNK_PROPERTY(P_UNICODE_FORMATTED_TEXT, BinaryString, MCField, UnicodeFormattedText)
	DEFINE_RW_OBJ_CHAR_CHUNK_PROPERTY(P_RTF_TEXT, String, MCField, RtfText)
	DEFINE_RW_OBJ_CHAR_CHUNK_NON_EFFECTIVE_PROPERTY(P_HTML_TEXT, Any, MCField, HtmlText)
	DEFINE_RO_OBJ_CHAR_CHUNK_EFFECTIVE_PROPERTY(P_HTML_TEXT, Any, MCField, EffectiveHtmlText)
	DEFINE_RW_OBJ_CHAR_CHUNK_NON_EFFECTIVE_PROPERTY(P_STYLED_TEXT, Array, MCField, StyledText)
	DEFINE_RO_OBJ_CHAR_CHUNK_EFFECTIVE_PROPERTY(P_STYLED_TEXT, Array, MCField, EffectiveStyledText)
	DEFINE_RO_OBJ_CHAR_CHUNK_NON_EFFECTIVE_PROPERTY(P_FORMATTED_STYLED_TEXT, Array, MCField, FormattedStyledText)
	DEFINE_RO_OBJ_CHAR_CHUNK_EFFECTIVE_PROPERTY(P_FORMATTED_STYLED_TEXT, Array, MCField, EffectiveFormattedStyledText)

    // AL-2014-05-27: [[ Bug 12511 ]] charIndex is a char chunk property
	DEFINE_RO_OBJ_CHAR_CHUNK_PROPERTY(P_CHAR_INDEX, UInt32, MCField, CharIndex)
	DEFINE_RO_OBJ_CHAR_CHUNK_PROPERTY(P_LINE_INDEX, UInt32, MCField, LineIndex)
	DEFINE_RO_OBJ_CHAR_CHUNK_PROPERTY(P_FORMATTED_TOP, Int32, MCField, FormattedTop)
	DEFINE_RO_OBJ_CHAR_CHUNK_PROPERTY(P_FORMATTED_LEFT, Int32, MCField, FormattedLeft)
	DEFINE_RO_OBJ_CHAR_CHUNK_PROPERTY(P_FORMATTED_WIDTH, Int32, MCField, FormattedWidth)
	DEFINE_RO_OBJ_CHAR_CHUNK_PROPERTY(P_FORMATTED_HEIGHT, Int32, MCField, FormattedHeight)
	DEFINE_RO_OBJ_CHAR_CHUNK_PROPERTY(P_FORMATTED_RECT, Rectangle32, MCField, FormattedRect)
	DEFINE_RW_OBJ_CHAR_CHUNK_PROPERTY(P_LINK_TEXT, String, MCField, LinkText)
	DEFINE_RW_OBJ_CHAR_CHUNK_PROPERTY(P_IMAGE_SOURCE, String, MCField, ImageSource)
	DEFINE_RW_OBJ_CHAR_CHUNK_PROPERTY(P_METADATA, String, MCField, Metadata)
	DEFINE_RW_OBJ_LINE_CHUNK_PROPERTY(P_METADATA, String, MCField, Metadata)
	// PM-2015-07-06: [[ Bug 15577 ]] "visited" property should be RW
	DEFINE_RW_OBJ_CHAR_CHUNK_PROPERTY(P_VISITED, Bool, MCField, Visited)
	DEFINE_RO_OBJ_CHAR_CHUNK_ENUM_PROPERTY(P_ENCODING, InterfaceEncoding, MCField, Encoding)
	DEFINE_RW_OBJ_CHAR_CHUNK_MIXED_PROPERTY(P_FLAGGED, Bool, MCField, Flagged)
	DEFINE_RW_OBJ_CHAR_CHUNK_CUSTOM_PROPERTY(P_FLAGGED_RANGES, InterfaceFieldRanges, MCField, FlaggedRanges)
	DEFINE_RW_OBJ_LINE_CHUNK_MIXED_ENUM_PROPERTY(P_LIST_STYLE, InterfaceListStyle, MCField, ListStyle)
	DEFINE_RW_OBJ_LINE_CHUNK_MIXED_PROPERTY(P_LIST_DEPTH, OptionalUInt16, MCField, ListDepth)
	DEFINE_RW_OBJ_LINE_CHUNK_MIXED_PROPERTY(P_LIST_INDENT, OptionalInt16, MCField, ListIndent)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_LIST_INDEX, OptionalUInt16, MCField, ListIndex)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_LIST_INDEX, UInt16, MCField, ListIndex)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_FIRST_INDENT, OptionalInt16, MCField, FirstIndent)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_FIRST_INDENT, Int16, MCField, FirstIndent)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_LEFT_INDENT, OptionalInt16, MCField, LeftIndent)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_LEFT_INDENT, Int16, MCField, LeftIndent)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_RIGHT_INDENT, OptionalInt16, MCField, RightIndent)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_RIGHT_INDENT, Int16, MCField, RightIndent)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_OPTIONAL_ENUM_PROPERTY(P_TEXT_ALIGN, InterfaceTextAlign, MCField, TextAlign)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_ENUM_PROPERTY(P_TEXT_ALIGN, InterfaceTextAlign, MCField, TextAlign)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_SPACE_ABOVE, OptionalUInt16, MCField, SpaceAbove)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_SPACE_ABOVE, UInt16, MCField, SpaceAbove)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_SPACE_BELOW, OptionalUInt16, MCField, SpaceBelow)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_SPACE_BELOW, UInt16, MCField, SpaceBelow)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_LIST_PROPERTY(P_TAB_STOPS, ItemsOfLooseUInt, MCField, TabStops)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_LIST_PROPERTY(P_TAB_STOPS, ItemsOfLooseUInt, MCField, TabStops)
    DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_TAB_ALIGN, InterfaceFieldTabAlignments, MCField, TabAlignments)
    DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_TAB_ALIGN, InterfaceFieldTabAlignments, MCField, TabAlignments)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_BORDER_WIDTH, OptionalUInt8, MCField, BorderWidth)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_BORDER_WIDTH, UInt8, MCField, BorderWidth)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_BACK_COLOR, InterfaceNamedColor, MCField, BackColor)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_BACK_COLOR, InterfaceNamedColor, MCField, BackColor)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_BORDER_COLOR, InterfaceNamedColor, MCField, BorderColor)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_BORDER_COLOR, InterfaceNamedColor, MCField, BorderColor)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_HGRID, OptionalBool, MCField, HGrid)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_HGRID, Bool, MCField, HGrid)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_VGRID, OptionalBool, MCField, VGrid)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_VGRID, Bool, MCField, VGrid)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_DONT_WRAP, OptionalBool, MCField, DontWrap)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_DONT_WRAP, Bool, MCField, DontWrap)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_PADDING, OptionalUInt8, MCField, Padding)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_PADDING, UInt8, MCField, Padding)
	DEFINE_RW_OBJ_LINE_CHUNK_NON_EFFECTIVE_MIXED_LIST_PROPERTY(P_TAB_WIDTHS, ItemsOfLooseUInt, MCField, TabWidths)
	DEFINE_RO_OBJ_LINE_CHUNK_EFFECTIVE_MIXED_LIST_PROPERTY(P_TAB_WIDTHS, ItemsOfLooseUInt, MCField, TabWidths)
	DEFINE_RW_OBJ_LINE_CHUNK_MIXED_PROPERTY(P_INVISIBLE, Bool, MCField, Invisible)
    DEFINE_RW_OBJ_LINE_CHUNK_MIXED_PROPERTY(P_VISIBLE, Bool, MCField, Visible)
    
	DEFINE_RW_OBJ_CHAR_CHUNK_NON_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_FORE_COLOR, InterfaceNamedColor, MCField, ForeColor)
    DEFINE_RO_OBJ_CHAR_CHUNK_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_FORE_COLOR, InterfaceNamedColor, MCField, ForeColor)
    DEFINE_RW_OBJ_CHAR_CHUNK_NON_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_BACK_COLOR, InterfaceNamedColor, MCField, BackColor)
    DEFINE_RO_OBJ_CHAR_CHUNK_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_BACK_COLOR, InterfaceNamedColor, MCField, BackColor)
    DEFINE_RW_OBJ_CHAR_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_TEXT_FONT, OptionalString, MCField, TextFont)
    DEFINE_RO_OBJ_CHAR_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_TEXT_FONT, OptionalString, MCField, TextFont)
    DEFINE_RW_OBJ_CHAR_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_TEXT_SIZE, OptionalUInt16, MCField, TextSize)
    DEFINE_RO_OBJ_CHAR_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_TEXT_SIZE, UInt16, MCField, TextSize)
	DEFINE_RW_OBJ_CHAR_CHUNK_NON_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_TEXT_STYLE, InterfaceTextStyle, MCField, TextStyle)
	DEFINE_RO_OBJ_CHAR_CHUNK_EFFECTIVE_MIXED_CUSTOM_PROPERTY(P_TEXT_STYLE, InterfaceTextStyle, MCField, TextStyle)
	DEFINE_RW_OBJ_CHAR_CHUNK_NON_EFFECTIVE_MIXED_PROPERTY(P_TEXT_SHIFT, OptionalInt16, MCField, TextShift)
	DEFINE_RO_OBJ_CHAR_CHUNK_EFFECTIVE_MIXED_PROPERTY(P_TEXT_SHIFT, Int16, MCField, TextShift)
    
    DEFINE_RW_OBJ_CHAR_CHUNK_NON_EFFECTIVE_MIXED_ARRAY_PROPERTY(P_TEXT_STYLE, OptionalBool, MCField, TextStyleElement)
	DEFINE_RO_OBJ_CHAR_CHUNK_EFFECTIVE_MIXED_ARRAY_PROPERTY(P_TEXT_STYLE, Bool, MCField, TextStyleElement)
};

MCObjectPropertyTable MCField::kPropertyTable =
{
	&MCControl::kPropertyTable,
	sizeof(kProperties) / sizeof(kProperties[0]),
	&kProperties[0],
	nil,
};

////////////////////////////////////////////////////////////////////////////////

enum MCInterfaceFieldStyle
{
	kMCFieldStyleScrolling,
	kMCFieldStyleRectangle,
	kMCFieldStyleTransparent,
	kMCFieldStyleShadow,
	kMCFieldStyleShowBorder,
};

//////////

static MCExecEnumTypeElementInfo _kMCInterfaceFieldStyleElementInfo[] =
{	
	{ MCscrollingstring, kMCFieldStyleScrolling, false },
	{ MCrectanglestring, kMCFieldStyleRectangle, false },
	{ MCtransparentstring, kMCFieldStyleTransparent, false },
	{ MCshadowstring, kMCFieldStyleShadow, false },
	{ MCopaquestring, kMCFieldStyleShowBorder, false },
};

static MCExecEnumTypeElementInfo _kMCInterfaceFieldCursorMovementElementInfo[] =
{
    { "default", kMCFieldCursorMovementDefault, false },
    { "visual", kMCFieldCursorMovementVisual, false },
    { "logical", kMCFieldCursorMovementLogical, false },
};

static MCExecEnumTypeElementInfo _kMCInterfaceTextDirectionElementInfo[] =
{
    { "auto", kMCTextDirectionAuto, false },
    { "rtl", kMCTextDirectionRTL, false },
    { "ltr", kMCTextDirectionLTR, false },
};

static MCExecEnumTypeInfo _kMCInterfaceFieldStyleTypeInfo =
{
	"Interface.FieldStyle",
	sizeof(_kMCInterfaceFieldStyleElementInfo) / sizeof(MCExecEnumTypeElementInfo),
	_kMCInterfaceFieldStyleElementInfo
};

static MCExecEnumTypeInfo _kMCInterfaceFieldCursorMovementTypeInfo =
{
    "Interface.CursorMovement",
    sizeof(_kMCInterfaceFieldCursorMovementElementInfo) / sizeof(MCExecEnumTypeElementInfo),
    _kMCInterfaceFieldCursorMovementElementInfo
};

static MCExecEnumTypeInfo _kMCInterfaceTextDirectionTypeInfo =
{
    "Interface.TextDirection",
    sizeof(_kMCInterfaceTextDirectionElementInfo) / sizeof(MCExecEnumTypeElementInfo),
    _kMCInterfaceTextDirectionElementInfo
};

static MCExecEnumTypeElementInfo _kMCInterfaceKeyboardTypeElementInfo[] =
{
    { "", kMCInterfaceKeyboardTypeNone, false},
    { "default", kMCInterfaceKeyboardTypeDefault, false},
    { "alphabet", kMCInterfaceKeyboardTypeAlphabet, false},
    { "numeric", kMCInterfaceKeyboardTypeNumeric, false},
    { "decimal", kMCInterfaceKeyboardTypeDecimal, false},
    { "number", kMCInterfaceKeyboardTypeNumber, false},
    { "phone", kMCInterfaceKeyboardTypePhone, false},
    { "email", kMCInterfaceKeyboardTypeEmail, false},
    { "url", kMCInterfaceKeyboardTypeUrl, false},
    { "contact", kMCInterfaceKeyboardTypeContact, false}
};

static MCExecEnumTypeInfo _kMCInterfaceKeyboardTypeTypeInfo =
{
    "Interface.KeyboardType",
    sizeof(_kMCInterfaceKeyboardTypeElementInfo) / sizeof(MCExecEnumTypeElementInfo),
    _kMCInterfaceKeyboardTypeElementInfo
};

MCExecEnumTypeInfo* kMCInterfaceKeyboardTypeTypeInfo = &_kMCInterfaceKeyboardTypeTypeInfo;

static MCExecEnumTypeElementInfo _kMCInterfaceReturnKeyTypeElementInfo[] =
{
    { "", kMCInterfaceReturnKeyTypeNone, false},
    { "default", kMCInterfaceReturnKeyTypeDefault, false},
    { "go", kMCInterfaceReturnKeyTypeGo, false},
    { "google", kMCInterfaceReturnKeyTypeGoogle, false},
    { "join", kMCInterfaceReturnKeyTypeJoin, false},
    { "next", kMCInterfaceReturnKeyTypeNext, false},
    { "route", kMCInterfaceReturnKeyTypeRoute, false},
    { "search", kMCInterfaceReturnKeyTypeSearch, false},
    { "send", kMCInterfaceReturnKeyTypeSend, false},
    { "yahoo", kMCInterfaceReturnKeyTypeYahoo, false},
    { "done", kMCInterfaceReturnKeyTypeDone, false},
    { "emergency call", kMCInterfaceReturnKeyTypeEmergencyCall, false}
};

static MCExecEnumTypeInfo _kMCInterfaceReturnKeyTypeTypeInfo =
{
    "Interface.ReturnKeyType",
    sizeof(_kMCInterfaceReturnKeyTypeElementInfo) / sizeof(MCExecEnumTypeElementInfo),
    _kMCInterfaceReturnKeyTypeElementInfo
};

MCExecEnumTypeInfo* kMCInterfaceReturnKeyTypeTypeInfo = &_kMCInterfaceReturnKeyTypeTypeInfo;

//////////

static void MCInterfaceFieldRangesParse(MCExecContext& ctxt, MCStringRef p_input, MCInterfaceFieldRanges& r_output)
{
    uindex_t t_length;
	t_length = MCStringGetLength(p_input);
    
    if (t_length == 0)
    {
        r_output . count = 0;
        return;
    }
    
	MCAutoArray<MCInterfaceFieldRange> t_list;
    
    bool t_success;
    t_success = true;
    
	uindex_t t_old_offset;
	t_old_offset = 0;
	uindex_t t_new_offset;
	t_new_offset = 0;
	
	while (t_success && t_old_offset <= t_length)
	{
		MCAutoStringRef t_uintx2_string;
		MCInterfaceFieldRange t_range;
		
		if (!MCStringFirstIndexOfChar(p_input, '\n', t_old_offset, kMCCompareExact, t_new_offset))
			t_new_offset = t_length;
		
        if (t_new_offset <= t_old_offset)
            break;
        
		if (t_success)
            t_success = MCStringCopySubstring(p_input, MCRangeMakeMinMax(t_old_offset, t_new_offset), &t_uintx2_string);
		
		if (t_success)
			t_success = MCU_stoui4x2(*t_uintx2_string, t_range . start, t_range . end);
		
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

static void MCInterfaceFieldRangesFormat(MCExecContext& ctxt, const MCInterfaceFieldRanges& p_input, MCStringRef& r_output)
{
    if (p_input . count == 0)
    {
        r_output = MCValueRetain(kMCEmptyString);
        return;
    }
    
	MCAutoStringRef t_list;
	bool t_success;
	t_success = MCStringCreateMutable(0, &t_list);
	
	for (uindex_t i = 0; i < p_input . count && t_success; i++)
	{
        if (t_success && i != 0)
			t_success = MCStringAppendNativeChar(*t_list, '\n');
		
		if (t_success)
			t_success = MCStringAppendFormat(*t_list, "%d,%d",
			                                 p_input . ranges[i] . start,
			                                 p_input . ranges[i] . end);
	}
	
	if (t_success)
        t_success = MCStringCopy(*t_list, r_output);
	
	if (t_success)
        return;
    
    ctxt . Throw();
}

static void MCInterfaceFieldRangesFree(MCExecContext& ctxt, MCInterfaceFieldRanges& p_input)
{
}

static MCExecCustomTypeInfo _kMCInterfaceFieldRangesTypeInfo =
{
	"Interface.FieldRanges",
	sizeof(MCInterfaceFieldRanges),
	(void *)MCInterfaceFieldRangesParse,
	(void *)MCInterfaceFieldRangesFormat,
	(void *)MCInterfaceFieldRangesFree
};

//////////

static void MCInterfaceFieldTabAlignmentsParse(MCExecContext& ctxt, MCStringRef p_input, MCInterfaceFieldTabAlignments& r_output)
{
	if (!MCField::parsetabalignments(p_input, r_output.m_alignments, r_output.m_count))
		ctxt.Throw();
}

static void MCInterfaceFieldTabAlignmentsFormat(MCExecContext& ctxt, const MCInterfaceFieldTabAlignments& p_input, MCStringRef& r_output)
{
	if (!MCField::formattabalignments(p_input.m_alignments, p_input.m_count, r_output))
		ctxt.Throw();
}

static void MCInterfaceFieldTabAlignmentsFree(MCExecContext& ctxt, MCInterfaceFieldTabAlignments& p_input)
{
    MCMemoryDelete(p_input.m_alignments);
}

static MCExecCustomTypeInfo _kMCInterfaceFieldTabAlignmentsTypeInfo =
{
    "Interface.FieldTabAlignments",
    sizeof(MCInterfaceFieldTabAlignments),
    (void *)MCInterfaceFieldTabAlignmentsParse,
    (void *)MCInterfaceFieldTabAlignmentsFormat,
    (void *)MCInterfaceFieldTabAlignmentsFree
};

//////////

MCExecEnumTypeInfo *kMCInterfaceFieldStyleTypeInfo = &_kMCInterfaceFieldStyleTypeInfo;
MCExecCustomTypeInfo *kMCInterfaceFieldRangesTypeInfo = &_kMCInterfaceFieldRangesTypeInfo;
MCExecEnumTypeInfo *kMCInterfaceFieldCursorMovementTypeInfo = &_kMCInterfaceFieldCursorMovementTypeInfo;
MCExecEnumTypeInfo *kMCInterfaceTextDirectionTypeInfo = &_kMCInterfaceTextDirectionTypeInfo;
MCExecCustomTypeInfo *kMCInterfaceFieldTabAlignmentsTypeInfo = &_kMCInterfaceFieldTabAlignmentsTypeInfo;

////////////////////////////////////////////////////////////////////////////////

void MCField::Relayout(bool reset, int4 xoffset, int4 yoffset)
{
    // SN-2014-11-24: [[ Bug 14053 ]] do_recompute was always called with true in 6.x (needed for the text alignment)
    // SN-2014-12-18: [[ Bug 14161 ]] We don't want to recompute all the paragraphs of a field at any change
    do_recompute(reset);
    
	if (reset)
		resetparagraphs();
	hscroll(xoffset, False);
	vscroll(yoffset, False);
	resetscrollbars(True);
}

void MCField::Redraw(bool reset, int4 xoffset, int4 yoffset)
{
	if (!opened)
		return;

    Relayout(reset, xoffset, yoffset);
	// MW-2011-08-18: [[ Layers ]] Invalidate the whole object.
	layer_redrawall();
}

void MCField::Rewrap(void)
{
	if (!opened)
		return;

	MCObjectKeeper t_keeper(this);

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
		message_with_args(MCM_scrollbar_drag, textx);
	if (!isdeleted() && texty != t_texty)
		message_with_args(MCM_scrollbar_drag, texty);
}

void MCField::UpdateScrollbars()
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

void MCField::GetAutoTab(MCExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_AUTO_TAB);
}

void MCField::SetAutoTab(MCExecContext& ctxt, bool setting)
{
	changeflag(setting, F_AUTO_TAB);
}

void MCField::GetDontSearch(MCExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_F_DONT_SEARCH);
}

void MCField::SetDontSearch(MCExecContext& ctxt, bool setting)
{
	changeflag(setting, F_F_DONT_SEARCH);
}

void MCField::GetDontWrap(MCExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_DONT_WRAP);
}

void MCField::SetDontWrap(MCExecContext& ctxt, bool setting)
{
	bool t_dirty;
	t_dirty = changeflag(setting, F_DONT_WRAP);

	if (flags & (F_LIST_BEHAVIOR | F_VGRID))
		flags |= F_DONT_WRAP;
	
	if (t_dirty)
		Redraw(true, textx, texty);
}

void MCField::GetFixedHeight(MCExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_FIXED_HEIGHT);
}

void MCField::SetFixedHeight(MCExecContext& ctxt, bool setting)
{
	// MW-2012-12-25: [[ Bug ]] Changing the fixedHeight requires a recalculation.
	if (changeflag(setting, F_FIXED_HEIGHT))
		Redraw(true, textx, texty);
}

void MCField::GetLockText(MCExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_LOCK_TEXT);
}

void MCField::DoSetInputControl(MCExecContext& ctxt, Properties which, bool setting)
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
			getstack()->clearibeam();
		}
		if (state & CS_KFOCUSED && !(flags & F_TRAVERSAL_ON))
		{
			unselect(True, True);
			getcard()->kfocusset(NULL);
		}
		
		// MW-2011-09-28: [[ Bug 9610 ]] If the lockText has changed then make sure
		//   keyboard state is in sync.
		if (t_was_locked != (getflag(F_LOCK_TEXT) == True) && getstate(CS_KFOCUSED))
			MCModeActivateIme(getstack(), !getflag(F_LOCK_TEXT));
		
		if (vscrollbar != NULL)
			vscrollbar->setflag(False, F_TRAVERSAL_ON);
		if (hscrollbar != NULL)
			hscrollbar->setflag(False, F_TRAVERSAL_ON);
        
		Redraw();
	}
}

void MCField::SetLockText(MCExecContext& ctxt, bool setting)
{
    DoSetInputControl(ctxt, P_LOCK_TEXT, setting);
}

void MCField::SetTraversalOn(MCExecContext& ctxt, bool setting)
{
    DoSetInputControl(ctxt, P_TRAVERSAL_ON, setting);
}

void MCField::GetSharedText(MCExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_SHARED_TEXT);
}

void MCField::SetSharedText(MCExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_SHARED_TEXT) && opened)
	{
        int4 t_oldx = textx;
        int4 t_oldy = texty;
        
		MCCdata *fptr;
		if (flags & F_SHARED_TEXT)
			fptr = getcarddata(fdata, 0, True);
		else
			fptr = getcarddata(fdata, getcard()->getid(), True);
		MCParagraph *pgptr = fptr->getparagraphs();
		fdata->setparagraphs(pgptr);
		fdata = fptr;
		fdata->setparagraphs(paragraphs);
		Redraw(true, t_oldx, t_oldy);
	}
}

void MCField::GetShowLines(MCExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_SHOW_LINES);
}

void MCField::SetShowLines(MCExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_SHOW_LINES))
		Redraw();
}

void MCField::GetHGrid(MCExecContext& ctxt, bool& r_setting)
{
    // AL-2014-03-31: [[ Bug 12070 ]] Get the F_HGRID flag.
	r_setting = getflag(F_HGRID);
}

void MCField::SetHGrid(MCExecContext& ctxt, bool setting)
{
	// MW-2012-12-25: [[ Bug ]] Changing the hGrid requires a recalculation.
    // AL-2014-03-31: [[ Bug 12070 ]] Set the F_HGRID flag.
	if (changeflag(setting, F_HGRID))
		Redraw(true, textx, texty);
}

void MCField::GetVGrid(MCExecContext& ctxt, bool& r_setting)
{
    // AL-2014-03-31: [[ Bug 12070 ]] Get the F_VGRID flag.
	r_setting = getflag(F_VGRID);
}

void MCField::SetVGrid(MCExecContext& ctxt, bool setting)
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

void MCField::GetStyle(MCExecContext& ctxt, intenum_t& r_style)
{
	if (flags & F_VSCROLLBAR)
		r_style = kMCFieldStyleScrolling;
	else if (!(flags & F_OPAQUE))
		r_style = kMCFieldStyleTransparent;
	else if (flags & F_SHADOW)
		r_style = kMCFieldStyleShadow;
	else if (!(flags & F_SHOW_BORDER))
		r_style = kMCFieldStyleShowBorder;
	else
		r_style = kMCFieldStyleRectangle;
}

void MCField::SetStyle(MCExecContext& ctxt, intenum_t p_style)
{
	uint4 tflags = flags;

	flags &= ~(F_DISPLAY_STYLE);
    int4 t_oldx = textx;
    int4 t_oldy = texty;
    
	if (p_style == kMCFieldStyleScrolling)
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
			delete hscrollbar;
			hscrollbar = NULL;
			flags &= ~F_HSCROLLBAR;
		}
		if (flags & F_VSCROLLBAR)
		{
			delete vscrollbar;
			vscrollbar = NULL;
			flags &= ~F_VSCROLLBAR;
		}
		switch (p_style)
		{
		case kMCFieldStyleTransparent:
			flags |= F_3D;
			break;
		case kMCFieldStyleShadow:
			flags |= F_SHOW_BORDER | F_OPAQUE | F_SHADOW;
			break;
		case kMCFieldStyleShowBorder:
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

void MCField::GetAutoHilite(MCExecContext& ctxt, bool& r_setting)
{
	r_setting = (flags & F_NO_AUTO_HILITE) == 0;
}

void MCField::SetAutoHilite(MCExecContext& ctxt, bool setting)
{
	changeflag(setting, F_NO_AUTO_HILITE);
	flags ^= F_NO_AUTO_HILITE;
}

void MCField::GetAutoArm(MCExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_F_AUTO_ARM);
}

void MCField::SetAutoArm(MCExecContext& ctxt, bool setting)
{
	changeflag(setting, F_F_AUTO_ARM);
}

void MCField::GetFirstIndent(MCExecContext& ctxt, integer_t& r_indent)
{
	r_indent = indent;
}

void MCField::SetFirstIndent(MCExecContext& ctxt, integer_t p_indent)
{
	indent = p_indent;
	// OXT-Beyond: the lines are laid out again, as for every other indent and
	// margin. They kept the breaks that they had, until something else laid
	// them out.
	Rewrap();
}

void MCField::GetWideMargins(MCExecContext& ctxt, bool& r_setting)
{
	r_setting = leftmargin >= widemargin;
}

void MCField::SetWideMargins(MCExecContext& ctxt, bool setting)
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

void MCField::GetHScroll(MCExecContext& ctxt, integer_t& r_scroll)
{
	r_scroll = textx;
}

void MCField::SetHScroll(MCExecContext& ctxt, integer_t scroll)
{
	DoSetHScroll(ctxt, textx, scroll);
}

void MCField::GetVScroll(MCExecContext& ctxt, integer_t& r_scroll)
{
	r_scroll = texty;
}

void MCField::SetVScroll(MCExecContext& ctxt, integer_t scroll)
{
	DoSetVScroll(ctxt, texty, scroll);
}

void MCField::GetHScrollbar(MCExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_HSCROLLBAR);
}

void MCField::SetHScrollbar(MCExecContext& ctxt, bool setting)
{
    if (changeflag(setting, F_HSCROLLBAR))
	{
        
		DoSetHScrollbar(ctxt, hscrollbar, scrollbarwidth);
		Redraw();
	}
}

void MCField::GetVScrollbar(MCExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_VSCROLLBAR);
}

void MCField::SetVScrollbar(MCExecContext& ctxt, bool setting)
{
    if (changeflag(setting, F_VSCROLLBAR))
	{	
		DoSetVScrollbar(ctxt, vscrollbar, scrollbarwidth);
		Redraw(true, textx, texty);
	}
}

void MCField::GetScrollbarWidth(MCExecContext& ctxt, uinteger_t& r_width)
{
	r_width = scrollbarwidth;
}

void MCField::SetScrollbarWidth(MCExecContext& ctxt, uinteger_t p_width)
{
	if (scrollbarwidth != p_width)
	{
		DoSetScrollbarWidth(ctxt, scrollbarwidth, p_width);
		Redraw(true, textx, texty);
	}
}

void MCField::GetFormattedWidth(MCExecContext& ctxt, integer_t& r_width)
{
	if (opened)
	{
		uint2 fwidth = getfwidth();
		r_width = textwidth + rect.width - fwidth + leftmargin + rightmargin
		          + (flags & F_VSCROLLBAR ? (flags & F_DONT_WRAP ? 0 : -vscrollbar->getrect().width) : 0);
	}
	else
		r_width = 0;
}

void MCField::GetFormattedHeight(MCExecContext& ctxt, integer_t& r_height)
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

void MCField::GetListBehavior(MCExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_LIST_BEHAVIOR);
}

void MCField::SetListBehavior(MCExecContext& ctxt, bool setting)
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
				MCscreen->addtimer(this, MCM_internal, MCInterfaceRateSettings() . blink_rate);
		Redraw(true, textx, texty);
	}
}

void MCField::GetMultipleHilites(MCExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_MULTIPLE_HILITES);
}

void MCField::SetMultipleHilites(MCExecContext& ctxt, bool setting)
{
	changeflag(setting, F_MULTIPLE_HILITES);
}

void MCField::GetNoncontiguousHilites(MCExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_NONCONTIGUOUS_HILITES);
}

void MCField::SetNoncontiguousHilites(MCExecContext& ctxt, bool setting)
{
	changeflag(setting, F_NONCONTIGUOUS_HILITES);
}

void MCField::GetText(MCExecContext& ctxt, uint32_t part, MCStringRef& r_text)
{
	if (exportastext(part, 0, INT32_MAX, r_text))
		return;

	ctxt . Throw();
}

void MCField::SetText(MCExecContext& ctxt, uint32_t part, MCStringRef p_text)
{
    // SN-2014-07-24: [[ Bug 12948 ]]  Fix for the horrendous slow-down:
    //  P_TEXT property for a field should call settext, not setpartialtext (avoid text formatting)
    settext(part, p_text, False);
}

void MCField::GetUnicodeText(MCExecContext& ctxt, uint32_t part, MCDataRef& r_text)
{
	MCAutoStringRef t_text;
	if (exportastext(part, 0, INT32_MAX, &t_text))
		if (MCStringEncode(*t_text, kMCStringEncodingUTF16, false, r_text))
			return;
	
	ctxt . Throw();
}

void MCField::SetUnicodeText(MCExecContext& ctxt, uint32_t part, MCDataRef p_text)
{
	MCAutoStringRef t_string;
	if (MCStringDecode(p_text, kMCStringEncodingUTF16, false, &t_string))
	{
		SetText(ctxt, part, *t_string);
		return;
	}
	
	ctxt . Throw();
}

void MCField::GetHtmlText(MCExecContext& ctxt, uint32_t part, MCValueRef& r_text)
{
	if (exportashtmltext(part, 0, INT32_MAX, false, (MCDataRef&)r_text))
		return;

	ctxt . Throw();
}

void MCField::SetHtmlText(MCExecContext& ctxt, uint32_t part, MCValueRef p_text)
{
	sethtml(part, p_text);
}

void MCField::GetEffectiveHtmlText(MCExecContext& ctxt, uint32_t part, MCValueRef& r_text)
{
	if (exportashtmltext(part, 0, INT32_MAX, true, (MCDataRef&)r_text))
		return;

	ctxt . Throw();
}

void MCField::GetRtfText(MCExecContext& ctxt, uint32_t part, MCStringRef& r_text)
{
	if (exportasrtftext(part, 0, INT32_MAX, r_text))
		return;

	ctxt . Throw();
}

void MCField::SetRtfText(MCExecContext& ctxt, uint32_t part, MCStringRef p_text)
{
	setrtf(part, p_text);
}

// OXT-Beyond: the markdownText, from HyperXTalk (Emily-Elizabeth Howard,
//   commit 6d114085), called from MCChunk::getsetmarkdowntext (chunk.cpp)
void MCField::GetMarkdownText(MCExecContext& ctxt, uint32_t part, MCStringRef& r_text)
{
	if (exportasmarkdowntext(part, 0, INT32_MAX, r_text))
		return;

	ctxt . Throw();
}

void MCField::SetMarkdownText(MCExecContext& ctxt, uint32_t part, MCStringRef p_text)
{
	setmarkdown(part, p_text);
}

void MCField::GetStyledText(MCExecContext& ctxt, uint32_t part, MCArrayRef& r_array)
{
	if (exportasstyledtext(part, 0, INT32_MAX, false, false, r_array))
		return;

	ctxt . Throw();
}

void MCField::SetStyledText(MCExecContext& ctxt, uint32_t part, MCArrayRef p_array)
{
	setstyledtext(part, p_array);
}

void MCField::GetEffectiveStyledText(MCExecContext& ctxt, uint32_t part, MCArrayRef& r_array)
{
	if (exportasstyledtext(part, 0, INT32_MAX, false, true, r_array))
		return;

	ctxt . Throw();
}

void MCField::GetFormattedStyledText(MCExecContext& ctxt, uint32_t part, MCArrayRef& r_array)
{
	if (exportasstyledtext(part, 0, INT32_MAX, true, false, r_array))
		return;

	ctxt . Throw();
}

void MCField::GetEffectiveFormattedStyledText(MCExecContext& ctxt, uint32_t part, MCArrayRef& r_array)
{
	if (exportasstyledtext(part, 0, INT32_MAX, true, true, r_array))
		return;

	ctxt . Throw();
}

void MCField::GetPlainText(MCExecContext& ctxt, uint32_t part, MCStringRef& r_string)
{
	if (exportasplaintext(part, 0, INT32_MAX, r_string))
		return;

	ctxt . Throw();
}

void MCField::GetUnicodePlainText(MCExecContext& ctxt, uint32_t part, MCDataRef& r_string)
{
	MCAutoStringRef t_string;
	GetPlainText(ctxt, part, &t_string);
	if (ctxt . HasError())
		return;
	
	if (MCStringEncode(*t_string, kMCStringEncodingUTF16, false, r_string))
		return;
	
	ctxt . Throw();
}

void MCField::GetFormattedText(MCExecContext& ctxt, uint32_t part, MCStringRef& r_string)
{
	if (exportasformattedtext(part, 0, INT32_MAX, r_string))
		return;

	ctxt . Throw();
}

void MCField::SetFormattedText(MCExecContext& ctxt, uint32_t part, MCStringRef p_string)
{
    int4 t_oldx = textx;
    int4 t_oldy = texty;
	settext(part, p_string, True);
	Redraw(true, t_oldx, t_oldy);
}

void MCField::GetUnicodeFormattedText(MCExecContext& ctxt, uint32_t part, MCDataRef& r_string)
{
	MCAutoStringRef t_string;
	GetFormattedText(ctxt, part, &t_string);
	if (ctxt . HasError())
		return;
	
	if (MCStringEncode(*t_string, kMCStringEncodingUTF16, false, r_string))
		return;
	
	ctxt . Throw();
}

void MCField::SetUnicodeFormattedText(MCExecContext& ctxt, uint32_t part, MCDataRef p_string)
{
	MCAutoStringRef t_text;
	if (MCStringDecode(p_string, kMCStringEncodingUTF16, false, &t_text))
	{
		SetFormattedText(ctxt, part, *t_text);
		return;
	}

	ctxt . Throw();
}

void MCField::GetLabel(MCExecContext& ctxt, MCStringRef& r_string)
{
	r_string = MCValueRetain(label);
}

void MCField::SetLabel(MCExecContext& ctxt, MCStringRef p_string)
{
	MCValueAssign(label, p_string);
}

void MCField::GetToggleHilite(MCExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_TOGGLE_HILITE);
}

void MCField::SetToggleHilite(MCExecContext& ctxt, bool setting)
{
	changeflag(setting, F_TOGGLE_HILITE);
}

void MCField::GetThreeDHilite(MCExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_3D_HILITE);
}

void MCField::SetThreeDHilite(MCExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_3D_HILITE))
		Redraw();
}

void MCField::GetEncoding(MCExecContext& ctxt, uint32_t part, intenum_t& r_encoding)
{
    MCParagraph *pgptr = paragraphs;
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

void MCField::SetCursorMovement(MCExecContext& ctxt, intenum_t p_movement)
{
    cursor_movement = (MCInterfaceFieldCursorMovement)p_movement;
}

void MCField::GetCursorMovement(MCExecContext& ctxt, intenum_t &r_movement)
{
    r_movement = intenum_t(cursor_movement);
}

void MCField::SetTextDirection(MCExecContext& ctxt, intenum_t p_direction)
{
    text_direction = (MCTextDirection)p_direction;
    
    // AL-2014-16-07: [[ Bug 12814 ]] Redraw after setting text direction
    Redraw(true);
}

void MCField::GetTextDirection(MCExecContext& ctxt, intenum_t &r_direction)
{
    r_direction = intenum_t(text_direction);
}

void MCField::GetTextAlign(MCExecContext& ctxt, intenum_t*& r_align)
{
	intenum_t align;
	align = (intenum_t)(flags & F_ALIGNMENT);
	*r_align = align;
}

void MCField::SetTextAlign(MCExecContext& ctxt, intenum_t* align)
{
	flags &= ~F_ALIGNMENT;
	if (align == nil)
		flags |= F_ALIGN_LEFT;
	else
		flags |= *align;
    
	Redraw(true);
}

void MCField::GetEffectiveTextAlign(MCExecContext& ctxt, intenum_t& r_align)
{
	r_align = (flags & F_ALIGNMENT);
}

////////////////////////////////////////////////////////////////////////////////////////

void MCField::GetHilitedLines(MCExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_lines)
{
	if (!opened || !(flags & F_LIST_BEHAVIOR))
    {
        r_count = 0;
		return;
    }
    
	uint4 line = 0;
	MCParagraph *pgptr = paragraphs;

    MCAutoArray<uinteger_t> t_lines;
	do
	{
		line++;
		if (pgptr->gethilite())
            t_lines . Push(line);
		pgptr = pgptr->next();
	}
	while (pgptr != paragraphs);
    
    t_lines . Take(r_lines, r_count);
}

void MCField::SetHilitedLines(MCExecContext& ctxt, uindex_t p_count, uinteger_t* p_lines)
{
    if (!opened)
        return;
    if (flags & F_LIST_BEHAVIOR)
        sethilitedlines(p_lines, p_count, True);
    
    // MW-2011-08-18: [[ Layers ]] Just redraw the content (we don't need a recompute).
    MCControl::Redraw();
}

void MCField::GetFlaggedRanges(MCExecContext& ctxt, uint32_t p_part, MCInterfaceFieldRanges& r_ranges)
{
    if (flags & F_SHARED_TEXT)
		p_part = 0;
    GetFlaggedRangesOfCharChunk(ctxt, p_part, 0, INDEX_MAX, r_ranges);
}

void MCField::SetFlaggedRanges(MCExecContext& ctxt, uint32_t p_part, const MCInterfaceFieldRanges& p_ranges)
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
    for (uindex_t i = 0; i < p_ranges . count; i++)
    {
        // MW-2012-02-24: [[ FieldChars ]] Convert char indices to field indices.
        findex_t t_range_start, t_range_end;
        t_range_start = si;
        t_range_end = ei;
        resolvechars(p_part, t_range_start, t_range_end, p_ranges . ranges[i] . start - 1, p_ranges . ranges[i] . end - p_ranges . ranges[i] . start + 1);
        
        // MW-2012-03-23: [[ Bug 10118 ]] Both range_start and range_end are already
        //   offset from the start of the field.
        t_range_start = MCU_max(si, t_range_start);
        t_range_end = MCU_min(ei, t_range_end);

        // OXT-Beyond: a range that ends before it starts ("5,2") has no chars. It
        //   crashed the engine.
        if (t_range_start < t_range_end)
            SetFlaggedOfCharChunk(ctxt, p_part, t_range_start, t_range_end, true);
    }
}

void MCField::DoSetTabStops(MCExecContext& ctxt, bool is_relative, uindex_t p_count, uinteger_t *p_tabs)
{
    int4 t_oldx = textx;
    int4 t_oldy = texty;
    
    uint2 *t_new_tabs = nil;
    uindex_t t_count = 0;
    
    MCInterfaceTabStopsParse(ctxt, is_relative, p_tabs, p_count, t_new_tabs, t_count);
    
    // OXT-Beyond: the tab stops are C heap memory (MCAutoArray made these),
    //   so they are freed with MCMemoryDeleteArray, not delete.
    MCMemoryDeleteArray(tabs);
    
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

void MCField::SetTabStops(MCExecContext& ctxt, uindex_t p_count, uinteger_t *p_tabs)
{
    DoSetTabStops(ctxt, false, p_count, p_tabs);
}

void MCField::GetTabStops(MCExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_tabs)
{
    MCAutoArray<uinteger_t> t_tabs;
    
    for (uindex_t i = 0; i < ntabs; i++)
        t_tabs . Push(tabs[i]);

    t_tabs . Take(r_tabs, r_count);
}

void MCField::SetTabWidths(MCExecContext& ctxt, uindex_t p_count, uinteger_t *p_tabs)
{
    DoSetTabStops(ctxt, true, p_count, p_tabs);
}

void MCField::GetTabWidths(MCExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_tabs)
{
    MCAutoArray<uinteger_t> t_tabs;
    uinteger_t t_previous_tab;
    t_previous_tab = 0;
    
    for (uindex_t i = 0; i < ntabs; i++)
    {
        t_tabs . Push(tabs[i] - t_previous_tab);
        t_previous_tab = tabs[i];
    }
    
    t_tabs . Take(r_tabs, r_count);
}

void MCField::SetTabAlignments(MCExecContext& ctxt, const MCInterfaceFieldTabAlignments& t_alignments)
{
    MCMemoryDelete(alignments);
    MCMemoryAllocateCopy(t_alignments.m_alignments, t_alignments.m_count * sizeof(intenum_t), alignments);
    nalignments = t_alignments.m_count;
    
    Redraw(true);
}

void MCField::GetTabAlignments(MCExecContext& ctxt, MCInterfaceFieldTabAlignments& r_alignments)
{
    MCMemoryAllocateCopy(alignments, nalignments * sizeof(intenum_t), r_alignments.m_alignments);
    r_alignments.m_count = nalignments;
}

void MCField::GetPageHeights(MCExecContext& ctxt, uindex_t& r_count, uinteger_t*& r_heights)
{
    MCAutoArray<uinteger_t> t_heights;
    if (opened)
    {
        MCParagraph *pgptr = paragraphs;
        uint2 height = getfheight();
        uint2 theight = height;
        MCLine *lastline = nil;
        uint2 j = 0;
        while (true)
        {
            MCLine *oldlast = lastline;
            if (!pgptr->pageheight(fixedheight, theight, lastline))
            {
                if (theight == height)
                {
                    t_heights . Push(pgptr->getheight(fixedheight));
                    lastline = nil;
                }
                else
                {
                    t_heights . Push(height - theight);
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
                t_heights . Push(height - theight);
            else
                t_heights . Push(height);
        }
    }
    
    t_heights . Take(r_heights, r_count);
}

void MCField::GetPageRanges(MCExecContext& ctxt, MCInterfaceFieldRanges& r_ranges)
{
    MCAutoArray<MCInterfaceFieldRange> t_ranges;
    if (opened)
    {
        MCParagraph *pgptr = paragraphs;
        uint2 height = getfheight();
        uint2 theight = height;
        // MW-2014-04-11: [[ Bug 12182 ]] Make sure we use uint4 for field indices.
        uint4 tstart = 1;
        uint4 tend = 0;
        MCLine *lastline = NULL;
        while (True)
        {
            MCInterfaceFieldRange t_range;
            MCLine *oldlast = lastline;
            if (!pgptr->pagerange(fixedheight, theight, tend, lastline))
            {
                t_range . start = tstart;
                t_range . end = tend;
                t_ranges . Push(t_range);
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
            MCInterfaceFieldRange t_range;
            t_range . start = tstart;
            t_range . end = tend;
            t_ranges . Push(t_range);
        }
    }
    t_ranges . Take(r_ranges . ranges, r_ranges . count);
}
////////////////////////////////////////////////////////////////////////////////////////

void MCField::SetShadow(MCExecContext& ctxt, const MCInterfaceShadow& p_shadow)
{
    MCControl::SetShadow(ctxt, p_shadow);
    // (OXT-Beyond: the scrollbars are beside the shadow)
    setsbrects();
    Redraw(true, textx, texty);
}

// OXT-Beyond: a wider shadow leaves less room for the text and the scrollbars. They
// stayed as they were until the field was opened again.
void MCField::SetShadowOffset(MCExecContext& ctxt, integer_t p_offset)
{
    MCControl::SetShadowOffset(ctxt, p_offset);
    setsbrects();
    Rewrap();
}

void MCField::SetShowBorder(MCExecContext& ctxt, bool setting)
{
    MCControl::SetShowBorder(ctxt, setting);
    Redraw(true, textx, texty);
}


void MCField::SetTextHeight(MCExecContext& ctxt, uinteger_t* height)
{
    MCObject::SetTextHeight(ctxt, height);
    Redraw(true, textx, texty);
}


void MCField::SetTextFont(MCExecContext& ctxt, MCStringRef font)
{
    MCObject::SetTextFont(ctxt, font);
    Redraw(true, textx, texty);
}


void MCField::SetTextSize(MCExecContext& ctxt, uinteger_t* size)
{
    MCObject::SetTextSize(ctxt, size);
    Redraw(true, textx, texty);
}


void MCField::SetTextStyle(MCExecContext& ctxt, const MCInterfaceTextStyle& p_style)
{
    MCObject::SetTextStyle(ctxt, p_style);
    Redraw(true, textx, texty);
}


void MCField::SetBorderWidth(MCExecContext& ctxt, uinteger_t width)
{
    MCObject::SetBorderWidth(ctxt, width);

    // OXT-Beyond: the scrollbars lie inside the border. They stayed where they
    //   were, over the border or away from it, until the field was opened again.
    if (opened)
        setsbrects();

    Redraw(true, textx, texty);
}


void MCField::Set3D(MCExecContext& ctxt, bool setting)
{
    MCObject::Set3D(ctxt, setting);
    UpdateScrollbars();
    Redraw(true, textx, texty);
}


void MCField::SetOpaque(MCExecContext& ctxt, bool setting)
{
    MCControl::SetOpaque(ctxt, setting);
    Redraw(true, textx, texty);
}


void MCField::SetEnabled(MCExecContext& ctxt, uint32_t part, bool setting)
{
    MCObject::SetEnabled(ctxt, part, setting);
    UpdateScrollbars();
    Redraw(true, textx, texty);
}


void MCField::SetDisabled(MCExecContext& ctxt, uint32_t part, bool setting)
{
    MCObject::SetDisabled(ctxt, part, setting);
    UpdateScrollbars();
    Redraw(true, textx, texty);
}

void MCField::SetLeftMargin(MCExecContext& ctxt, integer_t p_margin)
{
    MCControl::SetLeftMargin(ctxt, p_margin);
    Redraw(true, textx, texty);
}

void MCField::SetRightMargin(MCExecContext& ctxt, integer_t p_margin)
{
    MCControl::SetRightMargin(ctxt, p_margin);
    Redraw(true, textx, texty);
}

void MCField::SetTopMargin(MCExecContext& ctxt, integer_t p_margin)
{
    MCControl::SetTopMargin(ctxt, p_margin);
    Redraw(true, textx, texty);
}

void MCField::SetBottomMargin(MCExecContext& ctxt, integer_t p_margin)
{
    MCControl::SetBottomMargin(ctxt, p_margin);
    Redraw(true, textx, texty);
}

void MCField::SetMargins(MCExecContext& ctxt, const MCInterfaceMargins& p_margins)
{
    MCControl::SetMargins(ctxt, p_margins);
    Redraw(true, textx, texty);
}

void MCField::SetWidth(MCExecContext& ctxt, uinteger_t value)
{
    MCObject::SetWidth(ctxt, value);
    Redraw(true, textx, texty);
}

void MCField::SetHeight(MCExecContext& ctxt, uinteger_t value)
{
    MCObject::SetHeight(ctxt, value);
    Redraw(true, textx, texty);
}

void MCField::SetEffectiveWidth(MCExecContext& ctxt, uinteger_t value)
{
    MCObject::SetEffectiveWidth(ctxt, value);
    Redraw(true, textx, texty);
}

void MCField::SetEffectiveHeight(MCExecContext& ctxt, uinteger_t value)
{
    MCObject::SetEffectiveHeight(ctxt, value);
    Redraw(true, textx, texty);
}

void MCField::SetRectangle(MCExecContext& ctxt, MCRectangle p_rect)
{
    MCObject::SetRectangle(ctxt, p_rect);
    Redraw(true, textx, texty);
}

void MCField::SetEffectiveRectangle(MCExecContext& ctxt, MCRectangle p_rect)
{
    MCObject::SetEffectiveRectangle(ctxt, p_rect);
    Redraw(true, textx, texty);
}

void MCField::GetKeyboardType(MCExecContext& ctxt, intenum_t& r_type)
{
    r_type = static_cast<intenum_t>(keyboard_type);
}

void MCField::SetKeyboardType(MCExecContext& ctxt, intenum_t p_type)
{
    keyboard_type = static_cast<MCInterfaceKeyboardType>(p_type);
}

void MCField::GetReturnKeyType(MCExecContext& ctxt, intenum_t& r_type)
{
    r_type = static_cast<intenum_t>(return_key_type);
}

void MCField::SetReturnKeyType(MCExecContext& ctxt, intenum_t p_type)
{
    return_key_type = static_cast<MCInterfaceReturnKeyType>(p_type);
}
