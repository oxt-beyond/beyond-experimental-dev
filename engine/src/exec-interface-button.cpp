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
#include "inputstate.h"
#include "messagepath.h"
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
#include "oxttheme.h"
#include "menuparse.h"
#include "menukeys.h"
#include "menustate.h"
#include "font.h"
#include "graphics_util.h"

#include "exec-interface.h"
#include "nomemory.h"

// The names of the tabs of a tab menu: the lines of its text
static void menutabs(OXTArrayRef& x_tabs, OXTStringRef p_text)
{
	OXTArrayRef t_tabs = nil;
	if (OXTStringSplit(p_text, kOXTLineEndString, nil, kOXTStringOptionCompareExact, t_tabs))
		OXTValueAssignAndRelease(x_tabs, t_tabs);
	else
	{
		OXTValueAssign(x_tabs, kOXTEmptyArray);
		OXTNoMemoryTellScript();
	}
}

////////////////////////////////////////////////////////////////////////////////

OXTPropertyInfo OXTButton::kProperties[] =
{
	DEFINE_RW_OBJ_ENUM_PROPERTY(P_STYLE, InterfaceButtonStyle, OXTButton, Style)
	DEFINE_RW_OBJ_PROPERTY(P_AUTO_ARM, Bool, OXTButton, AutoArm)
	DEFINE_RW_OBJ_PROPERTY(P_AUTO_HILITE, Bool, OXTButton, AutoHilite)
	DEFINE_RW_OBJ_PROPERTY(P_ARM_BORDER, Bool, OXTButton, ArmBorder)
	DEFINE_RW_OBJ_PROPERTY(P_ARM_FILL, Bool, OXTButton, ArmFill)
	DEFINE_RW_OBJ_PROPERTY(P_HILITE_BORDER, Bool, OXTButton, HiliteBorder)
	DEFINE_RW_OBJ_PROPERTY(P_HILITE_FILL, Bool, OXTButton, HiliteFill)
	DEFINE_RW_OBJ_PROPERTY(P_SHOW_HILITE, Bool, OXTButton, ShowHilite)
	DEFINE_RW_OBJ_PROPERTY(P_ARM, Bool, OXTButton, Arm)

	DEFINE_RW_OBJ_PROPERTY(P_SHARED_HILITE, Bool, OXTButton, SharedHilite)
	DEFINE_RW_OBJ_PROPERTY(P_SHOW_ICON, Bool, OXTButton, ShowIcon)
	DEFINE_RW_OBJ_PROPERTY(P_SHOW_NAME, Bool, OXTButton, ShowName) 

	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_LABEL, String, OXTButton, Label)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_LABEL, String, OXTButton, Label)
	DEFINE_RW_OBJ_NON_EFFECTIVE_PROPERTY(P_UNICODE_LABEL, BinaryString, OXTButton, UnicodeLabel)
	DEFINE_RO_OBJ_EFFECTIVE_PROPERTY(P_UNICODE_LABEL, BinaryString, OXTButton, UnicodeLabel)
	DEFINE_RW_OBJ_PROPERTY(P_LABEL_WIDTH, UInt16, OXTButton, LabelWidth)
	DEFINE_RW_OBJ_PROPERTY(P_FAMILY, UInt16, OXTButton, Family)
	DEFINE_RW_OBJ_PROPERTY(P_VISITED, Bool, OXTButton, Visited)
	DEFINE_RW_OBJ_PROPERTY(P_MENU_HISTORY, UInt16, OXTButton, MenuHistory)
	DEFINE_RW_OBJ_PROPERTY(P_MENU_LINES, OptionalUInt16, OXTButton, MenuLines)
	DEFINE_RW_OBJ_PROPERTY(P_MENU_BUTTON, UInt16, OXTButton, MenuButton)
	DEFINE_RW_OBJ_PROPERTY(P_MENU_NAME, Name, OXTButton, MenuName)
	DEFINE_RW_OBJ_PROPERTY(P_ACCELERATOR_TEXT, String, OXTButton, AcceleratorText)
	DEFINE_RO_OBJ_PROPERTY(P_UNICODE_ACCELERATOR_TEXT, BinaryString, OXTButton, UnicodeAcceleratorText)
	DEFINE_RW_OBJ_PROPERTY(P_ACCELERATOR_KEY, OptionalString, OXTButton, AcceleratorKey)

	DEFINE_RW_OBJ_SET_PROPERTY(P_ACCELERATOR_MODIFIERS, InterfaceButtonAcceleratorModifiers, OXTButton, AcceleratorModifiers)
	
	DEFINE_RW_OBJ_PROPERTY(P_MNEMONIC, UInt16, OXTButton, Mnemonic)
	DEFINE_RO_OBJ_PROPERTY(P_FORMATTED_WIDTH, Int16, OXTButton, FormattedWidth)
	DEFINE_RO_OBJ_PROPERTY(P_FORMATTED_HEIGHT, Int16, OXTButton, FormattedHeight)
	DEFINE_RW_OBJ_PROPERTY(P_DEFAULT, Bool, OXTButton, Default)
	DEFINE_RW_OBJ_PROPERTY(P_TEXT, String, OXTButton, Text)
	DEFINE_RW_OBJ_PROPERTY(P_UNICODE_TEXT, BinaryString, OXTButton, UnicodeText)
    // SN-2014-06-25 [[ IconGravity ]]
    DEFINE_RW_OBJ_ENUM_PROPERTY(P_ICON_GRAVITY, InterfaceButtonIconGravity, OXTButton, IconGravity)
	
	DEFINE_RW_OBJ_CUSTOM_PROPERTY(P_ICON, InterfaceButtonIcon, OXTButton, Icon)
	DEFINE_RW_OBJ_CUSTOM_PROPERTY(P_ARMED_ICON, InterfaceButtonIcon, OXTButton, ArmedIcon)
	DEFINE_RW_OBJ_CUSTOM_PROPERTY(P_DISABLED_ICON, InterfaceButtonIcon, OXTButton, DisabledIcon)
	DEFINE_RW_OBJ_CUSTOM_PROPERTY(P_HILITED_ICON, InterfaceButtonIcon, OXTButton, HiliteIcon)
	DEFINE_RW_OBJ_CUSTOM_PROPERTY(P_VISITED_ICON, InterfaceButtonIcon, OXTButton, VisitedIcon)
	DEFINE_RW_OBJ_CUSTOM_PROPERTY(P_HOVER_ICON, InterfaceButtonIcon, OXTButton, HoverIcon)
    
    DEFINE_RW_OBJ_PART_CUSTOM_PROPERTY(P_HILITE, InterfaceTriState, OXTButton, Hilite)
    DEFINE_RW_OBJ_ENUM_PROPERTY(P_MENU_MODE, InterfaceButtonMenuMode, OXTButton, MenuMode)
    
    DEFINE_WO_OBJ_CHAR_CHUNK_PROPERTY(P_HILITE, Bool, OXTButton, Hilite)
    DEFINE_WO_OBJ_CHAR_CHUNK_PROPERTY(P_DISABLED, Bool, OXTButton, Disabled)
    DEFINE_WO_OBJ_CHAR_CHUNK_PROPERTY(P_ENABLED, Bool, OXTButton, Enabled)    
};

OXTObjectPropertyTable OXTButton::kPropertyTable =
{
	&OXTControl::kPropertyTable,
	sizeof(kProperties) / sizeof(kProperties[0]),
	&kProperties[0],
	nil,
};

////////////////////////////////////////////////////////////////////////////////

void OXTButton::UpdateIconAndMenus(void)
{
	reseticon();
	freemenu(False);
	findmenu(true);
	if (parent && parent->gettype() == CT_GROUP)
	{
		parent->setstate(True, CS_NEED_UPDATE);
		if (OXTMenusIsMenubar(parent.GetAs<OXTGroup>()) && !OXTMenusAreLocked())
			OXTscreen->updatemenubar(True);
	}
	Redraw();
}

////////////////////////////////////////////////////////////////////////////////

enum OXTInterfaceButtonStyle
{
	kOXTButtonStyleStandard = F_STANDARD,
	kOXTButtonStyleRoundrect = F_ROUNDRECT,
	kOXTButtonStyleCheck = F_CHECK,
	kOXTButtonStyleRadio = F_RADIO,
	kOXTButtonStyleMenu = F_MENU,
	kOXTButtonStyleOval = F_OVAL_BUTTON,
	kOXTButtonStyleRectangle = F_RECTANGLE,
	kOXTButtonStylePopup,
	kOXTButtonStyleTransparent,
	kOXTButtonStyleShadow,
	kOXTButtonStyleShowBorder,
};

//////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceButtonStyleElementInfo[] =
{	
	{ OXTstandardstring, kOXTButtonStyleStandard, false },
	{ "", kOXTButtonStyleStandard, false },
	{ OXTmenustring, kOXTButtonStyleMenu, false },
	{ OXTpopupstring, kOXTButtonStylePopup, false },
	{ OXTcheckboxstring, kOXTButtonStyleCheck, false },
	{ OXTradiobuttonstring, kOXTButtonStyleRadio, false },
	{ OXTroundrectstring, kOXTButtonStyleRoundrect, false },
	{ OXTrectanglestring, kOXTButtonStyleRectangle, false },
	{ OXTovalstring, kOXTButtonStyleOval, false },
	{ OXTtransparentstring, kOXTButtonStyleTransparent, false },
	{ OXTshadowstring, kOXTButtonStyleShadow, false },
	{ OXTopaquestring, kOXTButtonStyleShowBorder, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceButtonStyleTypeInfo =
{
	"Interface.ButtonStyle",
	sizeof(_kOXTInterfaceButtonStyleElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceButtonStyleElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTInterfaceButtonMenuModeElementInfo[] =
{	
	{ OXTtabstring, WM_TOP_LEVEL, false },
	{ OXTpulldownstring, WM_PULLDOWN, false },
	{ OXTpopupstring, WM_POPUP, false },
	{ OXToptionstring, WM_OPTION, false },
	{ OXTcascadestring, WM_CASCADE, false },
	{ OXTcombostring, WM_COMBO, false },
	{ "", WM_CLOSED, false },
};

static OXTExecEnumTypeInfo _kOXTInterfaceButtonMenuModeTypeInfo =
{
	"Interface.ButtonMenuMode",
	sizeof(_kOXTInterfaceButtonMenuModeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceButtonMenuModeElementInfo
};

//////////

enum OXTButtonAcceleratorModifiers
{
	kOXTButtonAcceleratorShiftBit = 0,
	kOXTButtonAcceleratorShift = 1 << kOXTButtonAcceleratorShiftBit,
	kOXTButtonAcceleratorControlBit = 1,
	kOXTButtonAcceleratorControl = 1 << kOXTButtonAcceleratorControlBit,
	kOXTButtonAcceleratorMod1Bit = 2,
	kOXTButtonAcceleratorMod1 = 1 << kOXTButtonAcceleratorMod1Bit,
#ifdef _MAC_DESKTOP
	kOXTButtonAcceleratorMacControlBit = 3,
	kOXTButtonAcceleratorMacControl = 1 << kOXTButtonAcceleratorMacControlBit,
#endif
	kOXTButtonAcceleratorCommandBit = 4,
	kOXTButtonAcceleratorCommand = 1 << kOXTButtonAcceleratorCommandBit,
	kOXTButtonAcceleratorOptionBit = 5,
	kOXTButtonAcceleratorOption = 1 << kOXTButtonAcceleratorOptionBit
};

static OXTExecSetTypeElementInfo _kOXTInterfaceButtonAcceleratorModifiersElementInfo[] =
{
	{ OXTshiftstring, kOXTButtonAcceleratorShiftBit },
#ifdef _MAC_DESKTOP
	{ OXTcommandstring, kOXTButtonAcceleratorControlBit },
	{ OXTcontrolstring, kOXTButtonAcceleratorMacControlBit },
#else
	{ OXTcontrolstring, kOXTButtonAcceleratorControlBit },
	{ OXTcommandstring, kOXTButtonAcceleratorCommandBit },
#endif
	{ OXTmod1string, kOXTButtonAcceleratorMod1Bit },
	{ OXToptionstring, kOXTButtonAcceleratorOptionBit },
};

static OXTExecSetTypeInfo _kOXTInterfaceButtonAcceleratorModifiersTypeInfo =
{
	"Interface.AcceleratorModifiers",
	sizeof(_kOXTInterfaceButtonAcceleratorModifiersElementInfo) / sizeof(OXTExecSetTypeElementInfo),
	_kOXTInterfaceButtonAcceleratorModifiersElementInfo
};

//////////

enum OXTInterfaceButtonIconType
{
    kOXTInterfaceButtonIconId,
    kOXTInterfaceButtonIconCustom
};

struct OXTInterfaceButtonIcon
{
    OXTInterfaceButtonIconType type;
    
    union
    {
        OXTStringRef custom;
        uint4 id;
    };
};

static void OXTInterfaceButtonIconParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTInterfaceButtonIcon& r_output)
{
    if (OXTU_stoui4(p_input, r_output . id))
        r_output . type = kOXTInterfaceButtonIconId;
    else
    {
        r_output . type = kOXTInterfaceButtonIconCustom;
        r_output . custom = OXTValueRetain(p_input);
    }
}

static void OXTInterfaceButtonIconFormat(OXTExecContext& ctxt, const OXTInterfaceButtonIcon& p_input, OXTStringRef& r_output)
{
    if (OXTStringFormat(r_output, "%d", p_input . id))
        return;
    
    ctxt . Throw();
}

static void OXTInterfaceButtonIconFree(OXTExecContext& ctxt, OXTInterfaceButtonIcon& p_input)
{
    if (p_input . type == kOXTInterfaceButtonIconCustom && p_input . custom != nil)
        OXTValueRelease(p_input . custom);
}

static OXTExecCustomTypeInfo _kOXTInterfaceButtonIconTypeInfo =
{
	"Interface.ButtonIcon",
	sizeof(OXTInterfaceButtonIcon),
	(void *)OXTInterfaceButtonIconParse,
	(void *)OXTInterfaceButtonIconFormat,
	(void *)OXTInterfaceButtonIconFree
};

//////////

// SN-2014-06-25: [[ MERGE-6.7 ]] Definition of the iconGravity relocated
// MW-2014-06-19: [[ IconGravity ]] Strings for the 'iconGravity' property.
static OXTExecEnumTypeElementInfo _kOXTInterfaceButtonIconGravityElementInfo[] =
{
	{ "", kOXTGravityNone, false },
	{ "left", kOXTGravityLeft, false },
	{ "right", kOXTGravityRight, false },
	{ "bottom", kOXTGravityBottom, false },
    // AL-2014-09-12: [[ Bug 13422 ]] Reinstate "top" value for gravity
    { "top", kOXTGravityTop, false },
	{ "topLeft", kOXTGravityTopLeft, false },
	{ "topRight", kOXTGravityTopRight, false },
	{ "bottomLeft", kOXTGravityBottomLeft, false },
	{ "bottomRight", kOXTGravityBottomRight, false },
    { "center", kOXTGravityCenter, false },
    { "resize", kOXTGravityResize, false },
    { "resizeAspect", kOXTGravityResizeAspect, false },
    { "resizeAspectFill", kOXTGravityResizeAspectFill, false }
};

static OXTExecEnumTypeInfo _kOXTInterfaceButtonIconGravityTypeInfo =
{
	"Interface.ButtonGravity",
	sizeof(_kOXTInterfaceButtonIconGravityElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
	_kOXTInterfaceButtonIconGravityElementInfo
};

////////////////////////////////////////////////////////////////////////////////

OXTExecEnumTypeInfo *kOXTInterfaceButtonStyleTypeInfo = &_kOXTInterfaceButtonStyleTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceButtonMenuModeTypeInfo = &_kOXTInterfaceButtonMenuModeTypeInfo;
OXTExecSetTypeInfo *kOXTInterfaceButtonAcceleratorModifiersTypeInfo = &_kOXTInterfaceButtonAcceleratorModifiersTypeInfo;
OXTExecCustomTypeInfo *kOXTInterfaceButtonIconTypeInfo = &_kOXTInterfaceButtonIconTypeInfo;
OXTExecEnumTypeInfo *kOXTInterfaceButtonIconGravityTypeInfo = &_kOXTInterfaceButtonIconGravityTypeInfo;

////////////////////////////////////////////////////////////////////////////////

void OXTButton::SetName(OXTExecContext& ctxt, OXTStringRef p_name)
{
	OXTObject::SetName(ctxt, p_name);

	if (!ctxt . HasError())
	{
		clearmnemonic();
		setupmnemonic();
	}
}

void OXTButton::GetStyle(OXTExecContext& ctxt, intenum_t& r_style)
{
	uint4 t_style;
	t_style = getstyleint(flags);

	if (t_style == F_MENU && getstack() -> hcaddress())
		r_style = kOXTButtonStylePopup;
	else if (F_ROUNDRECT <= t_style && t_style <= F_RECTANGLE)
		r_style = (OXTInterfaceButtonStyle)t_style;
	else if (!(flags & F_OPAQUE))
		r_style = kOXTButtonStyleTransparent;
	else if (flags & F_SHADOW)
		r_style = kOXTButtonStyleShadow;
	else if (!(flags & F_SHOW_BORDER))
		r_style = kOXTButtonStyleShowBorder;
	else
		r_style = kOXTButtonStyleStandard;
}

void OXTButton::SetStyle(OXTExecContext& ctxt, intenum_t p_style)
{
	flags &= ~(F_STYLE | F_DISPLAY_STYLE | F_ALIGNMENT);
	if (entry != NULL)
		deleteentry();

	switch (p_style)
	{
	case kOXTButtonStyleStandard:
		flags |= F_STANDARD | F_SHOW_BORDER | F_OPAQUE
				| F_ALIGN_CENTER | F_HILITE_BOTH | F_ARM_BORDER;
		break;
	case kOXTButtonStyleMenu:
	case kOXTButtonStylePopup:
		flags |= F_MENU | F_SHOW_BORDER | F_OPAQUE | F_ALIGN_CENTER | F_ARM_BORDER;
		if (menumode == WM_COMBO)
			createentry();
		if (menumode == WM_TOP_LEVEL)
		{
			menutabs(tabs, menustring);
		}
		break;
	case kOXTButtonStyleCheck:
		flags |= F_CHECK | F_ALIGN_LEFT;
		break;
	case kOXTButtonStyleRadio:
		flags |= F_RADIO | F_ALIGN_LEFT;
		flags &= ~F_SHARED_HILITE;
		break;
	case kOXTButtonStyleRoundrect:
		flags |=  F_ROUNDRECT | F_SHOW_BORDER | F_OPAQUE | F_ALIGN_CENTER | F_HILITE_FILL;
		break;
	case kOXTButtonStyleRectangle:
		flags |= F_RECTANGLE | F_SHOW_BORDER | F_OPAQUE
		        | F_ALIGN_CENTER | F_HILITE_BOTH | F_ARM_BORDER;
		break;
	case kOXTButtonStyleOval:
		flags |= F_OVAL_BUTTON | F_HILITE_FILL;
		break;
	case kOXTButtonStyleTransparent:
		flags |= F_STANDARD | F_ALIGN_CENTER;
		break;
	case kOXTButtonStyleShadow:
		flags |= F_STANDARD | F_SHOW_BORDER | F_OPAQUE
				| F_SHADOW | F_ALIGN_CENTER | F_HILITE_BOTH | F_ARM_BORDER;
		break;
	case kOXTButtonStyleShowBorder:
		flags |= F_STANDARD | F_OPAQUE
		        | F_ALIGN_CENTER | F_HILITE_FILL | F_ARM_BORDER;
		break;
	default:
		break;
	}
	// MW-2011-09-21: [[ Layers ]] Make sure the layerattrs are recomputed.
	m_layer_attr_changed = true;
	Redraw();
}

void OXTButton::GetAutoArm(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_AUTO_ARM);
}

void OXTButton::SetAutoArm(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_AUTO_ARM))
		Redraw();
}

void OXTButton::GetAutoHilite(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_AUTO_HILITE);
}

void OXTButton::SetAutoHilite(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_AUTO_HILITE))
		Redraw();
}

void OXTButton::GetArmBorder(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_ARM_BORDER);
}

void OXTButton::SetArmBorder(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_ARM_BORDER))
	{
		// MW-2011-09-21: [[ Layers ]] Changing the armBorder property
		//   affects the layer attrs.
		m_layer_attr_changed = true;
		Redraw();
	}
}

void OXTButton::GetArmFill(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_ARM_FILL);
}

void OXTButton::SetArmFill(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_ARM_FILL))
		Redraw();
}

void OXTButton::GetHiliteBorder(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_HILITE_BORDER);
}

void OXTButton::SetHiliteBorder(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_HILITE_BORDER))
	{
		// MW-2011-09-21: [[ Layers ]] Changing the hiliteBorder property
		//   affects the layer attrs.
		m_layer_attr_changed = true;
		Redraw();
	}
}

void OXTButton::GetHiliteFill(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_HILITE_FILL);
}

void OXTButton::SetHiliteFill(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_HILITE_FILL))
		Redraw();
}

void OXTButton::GetShowHilite(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_SHOW_HILITE);
}

void OXTButton::SetShowHilite(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_SHOW_HILITE))
		Redraw();
}

void OXTButton::GetArm(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getstate(CS_ARMED);
}

void OXTButton::SetArm(OXTExecContext& ctxt, bool setting)
{
	if (changestate(setting, CS_ARMED))
		Redraw();
}

void OXTButton::DoGetIcon(OXTExecContext& ctxt, Current_icon which, OXTInterfaceButtonIcon& r_icon)
{
    r_icon . type = kOXTInterfaceButtonIconId;
	r_icon . id = icons == NULL ? 0 : icons->iconids[which];
}

void OXTButton::DoSetIcon(OXTExecContext& ctxt, Current_icon which, const OXTInterfaceButtonIcon& p_icon)
{
    uint4 t_id;
    
	if (icons == NULL)
	{
		icons = new (nothrow) iconlist;
		memset(icons, 0, sizeof(iconlist));
	}
    
	if (p_icon . type == kOXTInterfaceButtonIconCustom)
	{
		// MW-2013-03-06: [[ Bug 10695 ]] When searching for the image to resolve to an id,
		//   make sure we use the behavior aware search function.
		OXTImage *ticon = resolveimagename(p_icon . custom);
		if (ticon != NULL)
			t_id = ticon->getid();
		else
			t_id = 0;
	}
    else
    {
        t_id = p_icon . id;
    }
    
	if (icons->iconids[which] != t_id)
	{
		icons->iconids[which] = t_id;

		if (icons->iconids[CI_ARMED] == 0 && icons->iconids[CI_DISABLED] == 0
		        && icons->iconids[CI_HILITED] == 0 && icons->iconids[CI_DEFAULT] == 0
						&& icons->iconids[CI_VISITED] == 0 && icons->iconids[CI_HOVER] == 0)
		{
			flags &= ~(F_SHOW_ICON | F_HAS_ICONS);
			if (icons->curicon != NULL)
			{
				icons->curicon->close();
			}
			delete icons;
			icons = NULL;
		}
		else
		{
			flags |= F_SHOW_ICON | F_HAS_ICONS;
			reseticon();
		}
	}
	
	Redraw();
}

void OXTButton::SetArmedIcon(OXTExecContext& ctxt, const OXTInterfaceButtonIcon& p_icon)
{
    DoSetIcon(ctxt, CI_ARMED, p_icon);
}

void OXTButton::GetArmedIcon(OXTExecContext& ctxt, OXTInterfaceButtonIcon& r_icon)
{
    DoGetIcon(ctxt, CI_ARMED, r_icon);
}

void OXTButton::SetDisabledIcon(OXTExecContext& ctxt, const OXTInterfaceButtonIcon& p_icon)
{
    DoSetIcon(ctxt, CI_DISABLED, p_icon);
}

void OXTButton::GetDisabledIcon(OXTExecContext& ctxt, OXTInterfaceButtonIcon& r_icon)
{
    DoGetIcon(ctxt, CI_DISABLED, r_icon);    
}

void OXTButton::SetIcon(OXTExecContext& ctxt, const OXTInterfaceButtonIcon& p_icon)
{
    DoSetIcon(ctxt, CI_DEFAULT, p_icon);
}

void OXTButton::GetIcon(OXTExecContext& ctxt, OXTInterfaceButtonIcon& r_icon)
{
    DoGetIcon(ctxt, CI_DEFAULT, r_icon);    
}

void OXTButton::SetHiliteIcon(OXTExecContext& ctxt, const OXTInterfaceButtonIcon& p_icon)
{
    DoSetIcon(ctxt, CI_HILITED, p_icon);
}

void OXTButton::GetHiliteIcon(OXTExecContext& ctxt, OXTInterfaceButtonIcon& r_icon)
{
    DoGetIcon(ctxt, CI_HILITED, r_icon);    
}

void OXTButton::SetVisitedIcon(OXTExecContext& ctxt, const OXTInterfaceButtonIcon& p_icon)
{
    DoSetIcon(ctxt, CI_VISITED, p_icon);
}

void OXTButton::GetVisitedIcon(OXTExecContext& ctxt, OXTInterfaceButtonIcon& r_icon)
{
    DoGetIcon(ctxt, CI_VISITED, r_icon);    
}

void OXTButton::SetHoverIcon(OXTExecContext& ctxt, const OXTInterfaceButtonIcon& p_icon)
{
    DoSetIcon(ctxt, CI_HOVER, p_icon);
}

void OXTButton::GetHoverIcon(OXTExecContext& ctxt, OXTInterfaceButtonIcon& r_icon)
{
    DoGetIcon(ctxt, CI_HOVER, r_icon);    
}

void OXTButton::GetIconGravity(OXTExecContext &ctxt, intenum_t &r_gravity)
{
    r_gravity = (intenum_t)m_icon_gravity;
}

void OXTButton::SetIconGravity(OXTExecContext &ctxt, intenum_t p_gravity)
{
    m_icon_gravity = (OXTGravity)p_gravity;
    
    // AL-2014-09-12: [[ Bug 13422 ]] Redraw after setting iconGravity
    Redraw();
}

void OXTButton::GetSharedHilite(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_SHARED_HILITE);
}

void OXTButton::SetSharedHilite(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_SHARED_HILITE))
		Redraw();
}
void OXTButton::GetShowIcon(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_SHOW_ICON);
}

void OXTButton::SetShowIcon(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_SHOW_ICON))
	{
		// MW-2011-09-21: [[ Layers ]] Changing the showIcon property
		//   affects the layer attrs.
		m_layer_attr_changed = true;
		Redraw();
	}
}

void OXTButton::GetShowName(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_SHOW_NAME);
}

void OXTButton::SetShowName(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_SHOW_NAME))
	{
		// MW-2011-09-21: [[ Layers ]] Changing the showName property
		//   affects the layer attrs.
		m_layer_attr_changed = true;
		Redraw();
	}
}

void OXTButton::GetLabel(OXTExecContext& ctxt, OXTStringRef& r_label)
{
	if (entry != NULL)
		r_label = OXTValueRetain(getlabeltext());
	else
		r_label = OXTValueRetain(label);
}

void OXTButton::SetLabel(OXTExecContext& ctxt, OXTStringRef p_label)
{
	// Make sure the label is up to date
	if (entry != NULL)
		getentrytext();
	
	// Don't make any changes if it isn't necessary
	if (OXTStringIsEqualTo(p_label, label, kOXTStringOptionCompareExact))
		return;
	
	OXTValueAssign(label, p_label);
    // SN-2014-08-05: [[ Bug 13100 ]] An empty label is not an issue,
    //  we need to rely on the F_LABEL flag
    // AL-2014-09-10: [[ Bug 13401 ]] If label is empty, the flag should reflect the lack of label
    if (OXTStringIsEmpty(label))
        flags &= ~F_LABEL;
    else
        flags |= F_LABEL;

	if (entry != NULL)
		entry->settext(0, label, False);
	
	clearmnemonic();
	setupmnemonic();
	Redraw();
}

void OXTButton::GetUnicodeLabel(OXTExecContext& ctxt, OXTDataRef& r_label)
{
	OXTStringRef t_label = nil;
	GetLabel(ctxt, t_label);
	if (OXTStringEncodeAndRelease(t_label, kOXTStringEncodingUTF16, false, r_label))
		return;
	OXTValueRelease(t_label);
	
	ctxt.Throw();
}

void OXTButton::SetUnicodeLabel(OXTExecContext& ctxt, OXTDataRef p_label)
{
	OXTAutoStringRef t_new_label;
	if (OXTStringDecode(p_label, kOXTStringEncodingUTF16, false, &t_new_label))
	{
		SetLabel(ctxt, *t_new_label);
		return;
	}
	
	ctxt.Throw();
}

void OXTButton::GetEffectiveLabel(OXTExecContext& ctxt, OXTStringRef& r_label)
{
	r_label = OXTValueRetain(getlabeltext());
}

void OXTButton::GetEffectiveUnicodeLabel(OXTExecContext& ctxt, OXTDataRef& r_label)
{
	OXTStringRef t_label = nil;
	GetEffectiveLabel(ctxt, t_label);
	if (OXTStringEncodeAndRelease(t_label, kOXTStringEncodingUTF16, false, r_label))
		return;
	OXTValueRelease(t_label);
	
	ctxt.Throw();
}

void OXTButton::GetLabelWidth(OXTExecContext& ctxt, uinteger_t& r_width)
{
	r_width = labelwidth;
}

void OXTButton::SetLabelWidth(OXTExecContext& ctxt, uinteger_t p_width)
{
	labelwidth = p_width;
	if (labelwidth == 0)
		flags &= ~F_LABEL_WIDTH;
	else
		flags |= F_LABEL_WIDTH;
	Redraw();
}

void OXTButton::GetFamily(OXTExecContext& ctxt, uinteger_t& r_family)
{
	r_family = family;
}

void OXTButton::SetFamily(OXTExecContext& ctxt, uinteger_t p_family)
{
	family = p_family;
}

void OXTButton::GetVisited(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getstate(CS_VISITED) == True;
}

void OXTButton::SetVisited(OXTExecContext& ctxt, bool setting)
{
	bool t_dirty;
	t_dirty = changestate(setting, CS_VISITED);

	reseticon();

	if (t_dirty)
		Redraw();
}

void OXTButton::GetMenuHistory(OXTExecContext& ctxt, uinteger_t& r_history)
{
	r_history = menuhistory;
}

void OXTButton::SetMenuHistory(OXTExecContext& ctxt, uinteger_t p_history)
{
	setmenuhistory(p_history);
}

void OXTButton::GetMenuLines(OXTExecContext& ctxt, uinteger_t*& r_lines)
{
	*r_lines = (uinteger_t)menulines;
}

void OXTButton::SetMenuLines(OXTExecContext& ctxt, uinteger_t* p_lines)
{
	if (p_lines != nil)
	{
		menulines = *p_lines;
		flags |= F_MENU_LINES;
	}
	else
	{
		flags &= ~F_MENU_LINES;
		menulines = DEFAULT_MENU_LINES;
	}
	freemenu(False);
}

void OXTButton::GetMenuButton(OXTExecContext& ctxt, uinteger_t& r_button)
{
	r_button = menubutton;
}

void OXTButton::SetMenuButton(OXTExecContext& ctxt, uinteger_t p_button)
{
	menubutton = p_button;
}

void OXTButton::GetMenuMode(OXTExecContext& ctxt, intenum_t& r_mode)
{
	r_mode = (intenum_t)menumode;
}

void OXTButton::SetMenuMode(OXTExecContext& ctxt, intenum_t p_mode)
{
	if (entry != nil)
		deleteentry();
	else
		freemenu(False);

	setmenumode((uint1)p_mode);
	
	if (p_mode == WM_COMBO)
		createentry();
	else if (p_mode == WM_TOP_LEVEL)
	{
		if (getstyleint(flags) == F_MENU)
		{
			menutabs(tabs, menustring);
		}
	}
	
	Redraw();
}

void OXTButton::GetMenuName(OXTExecContext& ctxt, OXTNameRef& r_name)
{
	r_name = OXTValueRetain(menuname);
}

void OXTButton::SetMenuName(OXTExecContext& ctxt, OXTNameRef p_name)
{
	freemenu(False);
	OXTValueAssign(menuname, p_name);

	if (opened)
	{
		if (findmenu(true) && menu.IsValid())
			menu->installaccels(getstack());
	}
}

void OXTButton::SetShowBorder(OXTExecContext& ctxt, bool setting)
{
	OXTControl::SetShowBorder(ctxt, setting);
	if (kOXTThemeIsAqua && menumode == WM_PULLDOWN)
	{
		freemenu(False);
		findmenu(true);
	}
	Redraw();
}

void OXTButton::GetAcceleratorText(OXTExecContext& ctxt, OXTStringRef& r_text)
{
	r_text = OXTValueRetain(acceltext);
}

void OXTButton::SetAcceleratorText(OXTExecContext& ctxt, OXTStringRef p_text)
{
	if (OXTStringIsEqualTo(acceltext, p_text, kOXTStringOptionCompareExact))
		return;
	OXTValueAssign(acceltext, p_text);
	Redraw();
}

void OXTButton::GetUnicodeAcceleratorText(OXTExecContext& ctxt, OXTDataRef& r_text)
{
	OXTDataRef t_text = nil;
	if (OXTStringEncode(acceltext, kOXTStringEncodingUTF16, false, t_text))
	{
		r_text = t_text;
		return;
	}
	
	ctxt.Throw();
}

void OXTButton::GetAcceleratorKey(OXTExecContext& ctxt, OXTStringRef& r_key)
{
	if (accelkey & 0xFF00)
	{
		const char *t_keyname = OXTLookupAcceleratorName(accelkey);
		if (t_keyname == NULL || OXTStringCreateWithCString(t_keyname, r_key))
			return;
	}
    else if (accelkey)
    {
        char t_accel_key = (char)accelkey;
        if (OXTStringFormat(r_key, "%c", t_accel_key))
            return;
    }
    else
        return;

	ctxt . Throw();
}

void OXTButton::SetAcceleratorKey(OXTExecContext& ctxt, OXTStringRef p_name)
{
	if (p_name != nil)
	{
		accelkey = OXTStringGetCharAtIndex(p_name, 0);
		if (OXTStringGetLength(p_name) > 1)
		{
			uint4 t_accelkey = OXTLookupAcceleratorKeysym(p_name);
			if (t_accelkey != 0)
				accelkey = t_accelkey;
		}
	}
	else
		accelkey = 0;
	OXTMenuKeysChange(this, accelkey, accelmods);
}


void OXTButton::GetAcceleratorModifiers(OXTExecContext& ctxt, intset_t& r_mods)
{
	r_mods = (intset_t)accelmods;
}

void OXTButton::SetAcceleratorModifiers(OXTExecContext& ctxt, intset_t p_mods)
{
	if (p_mods & kOXTButtonAcceleratorCommand)
	{
		p_mods ^= kOXTButtonAcceleratorCommand;
		p_mods |= kOXTButtonAcceleratorControl;
	}

	if (p_mods & kOXTButtonAcceleratorOption)
	{
		p_mods ^= kOXTButtonAcceleratorOption;
		p_mods |= kOXTButtonAcceleratorMod1;
	}
	accelmods = (uint1)p_mods;
	OXTMenuKeysChange(this, accelkey, accelmods);
}


void OXTButton::GetMnemonic(OXTExecContext& ctxt, uinteger_t& r_mnemonic)
{
	r_mnemonic = mnemonic;
}

void OXTButton::SetMnemonic(OXTExecContext& ctxt, uinteger_t p_mnemonic)
{		
	clearmnemonic();
	mnemonic = p_mnemonic;
	setupmnemonic();
	Redraw();
}

void OXTButton::GetFormattedWidth(OXTExecContext& ctxt, integer_t& r_width)
{
    // MW-2012-02-16: [[ FontRefs ]] As 'formatted' properties require
	//   access to the font, we must be open before we can compute them.
	if (opened)
	{
        // MW-2007-07-05: [[ Bug 2328 ]] - Formatted width of tab buttons incorrect.
		if (getstyleint(flags) == F_MENU && menumode == WM_TOP_LEVEL)
			r_width = (uinteger_t)formattedtabwidth();
		else
		{
			uint2 fwidth;
			
			OXTStringRef const t_label = getlabeltext();
			if (OXTStringIsEmpty(t_label))
				fwidth = 0;
			else
            {
                OXTAutoArrayRef lines;
                uindex_t line_count = 0;
                if (OXTStringSplit(t_label, OXTSTR("\n"), nil, kOXTCompareExact, &lines))
                    line_count = OXTArrayGetCount(*lines);
                else
                {
                    ctxt . Throw();
                    return;
                }
                int32_t max_length = 0;
                
                for (uindex_t i = 0; i < line_count; ++i)
                {
                    OXTValueRef line = nil;
                    (void)OXTArrayFetchValueAtIndex(*lines, i + 1, line);
                    OXTStringRef const string_line = static_cast<OXTStringRef>(line);
                    
                    int32_t string_line_length = OXTFontMeasureText(m_font, string_line, getstack() -> getdevicetransform());
                    
                    max_length = OXTMax<int32_t>(max_length, string_line_length);
                }
                fwidth = leftmargin + rightmargin + max_length;
            }
			if (flags & F_SHOW_ICON && icons != NULL)
			{
				reseticon();
				if (icons->curicon != NULL)
				{
					OXTRectangle trect = icons->curicon->getrect();
					if (trect.width > fwidth)
						fwidth = trect.width;
				}
			}
			else
            {
				if (getstyleint(flags) == F_CHECK || getstyleint(flags) == F_RADIO)
                {
                    fwidth += leftmargin + GetCheckSize();
                }
            }
			if (menumode == WM_OPTION)
				fwidth += optionrect.width + (optionrect.width >> 1);
			if (menumode == WM_CASCADE)
				fwidth += rect.height;
			r_width = fwidth;
		}
	}
	else
		r_width = 0;
}
void OXTButton::GetFormattedHeight(OXTExecContext& ctxt, integer_t& r_height)
{
	// MW-2012-02-16: [[ FontRefs ]] As 'formatted' properties require
	//   access to the font, we must be open before we can compute them.
	if (opened)
	{
		uint2 fheight;
		fheight = OXTRealToInteger<uint2>(topmargin + bottommargin + OXTFontGetAscent(m_font) + OXTFontGetDescent(m_font));
		if (flags & F_SHOW_ICON && icons != NULL)
		{
			reseticon();
			if (icons->curicon != NULL)
			{
				OXTRectangle trect = icons->curicon->getrect();
				if (trect.height > fheight)
					fheight = trect.height;
			}
		}
		else if ((getstyleint(flags) == F_CHECK || getstyleint(flags) == F_RADIO) && GetCheckSize() > fheight)
			fheight = GetCheckSize();
		else if (getstyleint(flags) == F_MENU && menumode == WM_TOP_LEVEL)
			fheight += 8;
		r_height = fheight;
	}
	else
		r_height = 0;
}

void OXTButton::GetDefault(OXTExecContext& ctxt, bool& r_setting)
{
	r_setting = getflag(F_DEFAULT);
}

void OXTButton::SetDefault(OXTExecContext& ctxt, bool setting)
{
	if (changeflag(setting, F_DEFAULT) && opened && 
		((flags & F_DEFAULT) != 0) != ((state & CS_SHOW_DEFAULT) != 0))
	{
		uint2 t_old_trans;
		t_old_trans = gettransient();
		if (flags & F_DEFAULT)
		{
			getcard()->setdefbutton(this);
			state |= CS_SHOW_DEFAULT;
		}
		else
		{
			getcard()->freedefbutton(this);
			state &= ~CS_SHOW_DEFAULT;
		}
		// MW-2011-08-18: [[ Layers ]] Invalidate the whole object, noting
		//   possible change in transient.
		layer_transientchangedandredrawall(t_old_trans);
	}
}	

void OXTButton::SetTextFont(OXTExecContext& ctxt, OXTStringRef p_font)
{
	OXTObject::SetTextFont(ctxt, p_font);

	if (!ctxt . HasError())
	{
		if (entry != nil)
			entry -> SetTextFont(ctxt, p_font);

		UpdateIconAndMenus();
	}
}

void OXTButton::SetTextHeight(OXTExecContext& ctxt, uinteger_t* p_height)
{
	OXTObject::SetTextHeight(ctxt, p_height);

	if (!ctxt . HasError())
	{
		if (entry != nil)
			entry -> SetTextHeight(ctxt, p_height);

		UpdateIconAndMenus();
	}
}

void OXTButton::SetTextSize(OXTExecContext& ctxt, uinteger_t* p_size)
{
	OXTObject::SetTextSize(ctxt, p_size);

	if (!ctxt . HasError())
	{
		if (entry != nil)
			entry -> SetTextSize(ctxt, p_size);

		UpdateIconAndMenus();
	}
}

void OXTButton::SetTextStyle(OXTExecContext& ctxt, const OXTInterfaceTextStyle& p_style)
{
	OXTObject::SetTextStyle(ctxt, p_style);

	if (!ctxt . HasError())
	{
		if (entry != nil)
			entry -> SetTextStyle(ctxt, p_style);

		UpdateIconAndMenus();
	}
}

void OXTButton::SetEnabled(OXTExecContext& ctxt, uint32_t part, bool flag)
{
	OXTObject::SetEnabled(ctxt, part, flag);

	if (!ctxt . HasError())
	{
		if (entry != nil)
			entry -> SetEnabled(ctxt, part, flag);

		UpdateIconAndMenus();
	}
}

void OXTButton::SetDisabled(OXTExecContext& ctxt, uint32_t part, bool flag)
{
	OXTObject::SetDisabled(ctxt, part, flag);

	if (!ctxt . HasError())
	{
		if (entry != nil)
			entry -> SetDisabled(ctxt, part, flag);

		UpdateIconAndMenus();
	}
}

void OXTButton::GetText(OXTExecContext& ctxt, OXTStringRef& r_text)
{
	r_text = OXTValueRetain(menustring);
}

void OXTButton::SetText(OXTExecContext& ctxt, OXTStringRef p_text)
{
	if (OXTStringIsEqualTo(menustring, p_text, kOXTStringOptionCompareExact))
	{
		if (resetlabel())
            Redraw();
		return;
	}
	
	freemenu(False);
	OXTValueAssign(menustring, p_text);
	if (!OXTStringIsEmpty(p_text))
    {
        flags |= F_MENU_STRING;
		findmenu(true);
    }
	else
    {
        flags &= ~F_MENU_STRING;
    }
	menuhistory = 1;
    
    bool t_dirty = (resetlabel() || menumode == WM_TOP_LEVEL);
    
	if (parent && parent->gettype() == CT_GROUP)
	{
		parent->setstate(True, CS_NEED_UPDATE);
		if (OXTMenusIsMenubar(parent.GetAs<OXTGroup>()) && !OXTMenusAreLocked())
			OXTscreen->updatemenubar(True);
	}
	if (t_dirty)
        Redraw();
}

void OXTButton::GetUnicodeText(OXTExecContext& ctxt, OXTDataRef& r_text)
{
	OXTStringRef t_text = nil;
	GetText(ctxt, t_text);
	if (OXTStringEncodeAndRelease(t_text, kOXTStringEncodingUTF16, false, r_text))
		return;
	OXTValueRelease(t_text);
	
	ctxt.Throw();
}

void OXTButton::SetUnicodeText(OXTExecContext& ctxt, OXTDataRef p_text)
{
	OXTAutoStringRef t_new_text;
	if (OXTStringDecode(p_text, kOXTStringEncodingUTF16, false, &t_new_text))
	{
		SetText(ctxt, *t_new_text);
		return;
	}
	
	ctxt.Throw();
}

void OXTButton::SetCantSelect(OXTExecContext& ctxt, bool setting)
{
	// MW-2005-08-16: [[Bug 2820]] If we can't be selected, let us make sure our field can't either!
	// MW-2005-09-05: [[Bug 3167]] Only set the entry's property if it exists!
	if (entry != NULL)
		entry -> SetCantSelect(ctxt, setting);
	OXTObject::SetCantSelect(ctxt, setting);
}

void OXTButton::SetMargins(OXTExecContext& ctxt, const OXTInterfaceMargins& p_margins)
{
    OXTControl::SetMargins(ctxt, p_margins);
    
    if (entry != nil)
        entry -> SetMargins(ctxt, p_margins);
}

void OXTButton::GetHilite(OXTExecContext& ctxt, uint32_t p_part, OXTInterfaceTriState& r_hilite)
{
    r_hilite.value = gethilite(p_part);
}

void OXTButton::SetHilite(OXTExecContext& ctxt, uint32_t p_part, const OXTInterfaceTriState& p_hilite)
{
    if (sethilite(p_part, p_hilite.value))
    {
        if (state & CS_HILITED)
        {
            // MH-2007-03-20: [[ Bug 4035 ]] If the hilite of a radio button is set programmatically, other radio buttons were not unhilited if the radiobehavior of the group is set.
            if (getstyleint(flags) == F_RADIO && parent -> gettype() == CT_GROUP)
            {
                OXTGroup *gptr = parent.GetAs<OXTGroup>();
                gptr->radio(p_part, this);
            }
            radio();
        }
        reseticon();
        Redraw();
    }
}

void OXTButton::SetChunkProp(OXTExecContext& ctxt, uint32_t p_part, int32_t p_start, int32_t p_finish, Properties which, bool setting)
{
    OXTObjectChunkPtr t_obj_chunk;
    t_obj_chunk . object = this;
    t_obj_chunk . part_id = p_part;
    t_obj_chunk . mark . start = p_start;
    t_obj_chunk . mark . finish = p_finish;
    
    if (which == P_DISABLED)
    {
        if (setting)
            OXTInterfaceExecDisableChunkOfButton(ctxt, t_obj_chunk);
        else
            OXTInterfaceExecEnableChunkOfButton(ctxt, t_obj_chunk);
    }
    else
    {
        if (setting)
            OXTInterfaceExecHiliteChunkOfButton(ctxt, t_obj_chunk);
        else
            OXTInterfaceExecUnhiliteChunkOfButton(ctxt, t_obj_chunk);
    }
}

void OXTButton::SetDisabledOfCharChunk(OXTExecContext& ctxt, uint32_t p_part, int32_t p_start, int32_t p_finish, bool setting)
{
    SetChunkProp(ctxt, p_part, p_start, p_finish, P_DISABLED, setting);
}

void OXTButton::SetEnabledOfCharChunk(OXTExecContext& ctxt, uint32_t p_part, int32_t p_start, int32_t p_finish, bool setting)
{
    SetChunkProp(ctxt, p_part, p_start, p_finish, P_DISABLED, !setting);
}

void OXTButton::SetHiliteOfCharChunk(OXTExecContext& ctxt, uint32_t p_part, int32_t p_start, int32_t p_finish, bool setting)
{
    SetChunkProp(ctxt, p_part, p_start, p_finish, P_HILITE, setting);
}

////////////////////////////////////////////////////////////////////////////////

// (exec.h) A line of the text of a button that has a menu, with the marks of the menu's items

static void OXTInterfaceExecChangeChunkOfButton(OXTExecContext& ctxt, OXTObjectChunkPtr p_target, Properties p_prop, bool p_value)
{
	OXTStringRef t_value = nil;
	p_target . object -> getstringprop(ctxt, p_target . part_id, P_TEXT, False, t_value);

	if (ctxt . HasError())
		return;
	if (!OXTStringMutableCopyAndRelease(t_value, t_value))
	{
		OXTValueRelease(t_value);
		ctxt . Throw();
		return;
	}

	int4 start;
	start = p_target . mark . start;

	// OXT-Beyond: (an item may be empty, and one that is not there is behind the
	// last: there is no char to look at)
	auto t_is = [&t_value](int4 p_index, char p_char)
	{
		return uindex_t(p_index) < OXTStringGetLength(t_value)
			&& OXTStringGetNativeCharAtIndex(t_value, p_index) == char_t(p_char);
	};

	bool t_changed, t_success;
	t_changed = false;
	t_success = true;
	if (p_prop == P_DISABLED)
		if (p_value)
		{
			if (!t_is(start, '('))
		        t_success = OXTStringInsert(t_value, start, OXTSTR("(")), t_changed = true;
		}
		else
		{
			 if (t_is(start, '('))
		        t_success = OXTStringRemove(t_value, OXTRangeMake(start, 1)), t_changed = true;
		}
	else
	{
		if (t_is(start, '('))
			start++;
		// OXT-Beyond: only behind "!" is it a mark, and not the second letter of
		//   the item's own words ("one" became "oce", and "screen" "snreen")
		if (!t_is(start, '!'))
			;
		else if (p_value)
		{
			if (t_is(start + 1, 'n'))
		        t_success = OXTStringReplace(t_value, OXTRangeMake(start + 1, 1), OXTSTR("c")), t_changed = true;
			else
				if (t_is(start + 1, 'u'))
					t_success = OXTStringReplace(t_value, OXTRangeMake(start + 1, 1), OXTSTR("r")), t_changed = true;
		}
		else
		{
			if (t_is(start + 1, 'c'))
		        t_success = OXTStringReplace(t_value, OXTRangeMake(start + 1, 1), OXTSTR("n")), t_changed = true;
			else
				if (t_is(start + 1, 'r'))
					t_success = OXTStringReplace(t_value, OXTRangeMake(start + 1, 1), OXTSTR("u")), t_changed = true;
		}
	}

	if (!t_success)
		ctxt . Throw();
	else if (t_changed)
	{
		p_target . object->setstringprop(ctxt, p_target . part_id, P_TEXT, False, t_value);    
	}
	OXTValueRelease(t_value);
}

void OXTInterfaceExecEnableChunkOfButton(OXTExecContext& ctxt, OXTObjectChunkPtr p_target)
{
	OXTInterfaceExecChangeChunkOfButton(ctxt, p_target, P_DISABLED, false); 
}

void OXTInterfaceExecDisableChunkOfButton(OXTExecContext& ctxt, OXTObjectChunkPtr p_target)
{
	OXTInterfaceExecChangeChunkOfButton(ctxt, p_target, P_DISABLED, true);
}

void OXTInterfaceExecHiliteChunkOfButton(OXTExecContext& ctxt, OXTObjectChunkPtr p_target)
{
	OXTInterfaceExecChangeChunkOfButton(ctxt, p_target, P_HILITE, true);
}

void OXTInterfaceExecUnhiliteChunkOfButton(OXTExecContext& ctxt, OXTObjectChunkPtr p_target)
{ 
	OXTInterfaceExecChangeChunkOfButton(ctxt, p_target, P_HILITE, false);
}

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////

void OXTInterfaceExecPopupButton(OXTExecContext& ctxt, OXTButton *p_target, OXTPoint *p_at)
{
	// OXT-Beyond: with the mouse over none of the program's stacks (a dialog
	// has just closed under it, the script runs from a timer, the mouse is
	// over another program) there is no mouse stack, and "popup button"
	// ended in the error "subwindow: no such stack" (583), in LiveCode
	// Community too (openxtalk.org, "popup after answer"). The menu now
	// opens from the button's own stack: at the mouse, or at the point
	// given, which is then in that stack. With a mouse stack nothing
	// changes.
	if (OXTInputGetMouseStack() == nil)
	{
		OXTStack *t_stack;
		t_stack = p_target -> getstack();
		if (t_stack == nil || t_stack -> getw() == nil)
		{
			ctxt . LegacyThrow(EE_SUBWINDOW_NOSTACK);
			return;
		}
		
		if (p_at == nil)
		{
			int16_t t_x, t_y;
			OXTscreen -> querymouse(t_x, t_y);
			OXTPoint t_loc;
			t_loc = t_stack -> globaltostackloc(OXTPointMake(t_x, t_y));
			OXTInputSetMouseLoc(t_loc . x, t_loc . y);
		}
		OXTInputSetMouseStack(t_stack);
	}
    
	if (p_at != nil)
	{
		OXTInputSetMouseLoc(p_at -> x, p_at -> y);
	}

	// (A handler of mouseRelease may delete the button)
	OXTObjectKeeper t_keeper(p_target);
	p_target->setmenumode(WM_POPUP);
	if (p_target->findmenu())
	{
		// IM-2015-03-10: [[ Bug 14851 ]] Send mouseup release for each depressed button.
		uint16_t t_state;
		t_state = OXTInputGetButtons();
		
		uint16_t t_which;
		t_which = 1;
		
		while (t_state)
		{
			if ((t_state & 0x1) && OXTMessagePathGetTarget())
				OXTMessagePathGetTarget() -> mup(t_which, true);
			t_state >>= 1;
			t_which += 1;
		}
		
		p_target->openmenu(True);
	}
}
