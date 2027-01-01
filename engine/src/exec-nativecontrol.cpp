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
#include "util.h"

#include "oxterror.h"
#include "scriptcontexts.h"

#include "printer.h"
#include "globals.h"
#include "hooks.h"
#include "dispatch.h"
#include "stack.h"
#include "image.h"
#include "player.h"
#include "param.h"
#include "eventqueue.h"
#include "exec.h"

#include "mblsyntax.h"
#include "mblcontrol.h"

////////////////////////////////////////////////////////////////////////////////

static bool OXTParseRGBA(OXTStringRef p_data, bool p_require_alpha, uint1 &r_red, uint1 &r_green, uint1 &r_blue, uint1 &r_alpha)
{
	bool t_success = true;
	Boolean t_parsed;
	uint2 r, g, b, a;

    OXTAutoStringRefAsCString t_data_str;
    if (t_success)
        t_success = t_data_str.Lock(p_data);
    const char *t_data = *t_data_str;
    uint32_t l = t_data_str.Size();

	if (t_success)
	{
		r = OXTU_max(0, OXTU_min(255, OXTU_strtol(t_data, l, ',', t_parsed)));
		t_success = t_parsed;
	}
	if (t_success)
	{
		g = OXTU_max(0, OXTU_min(255, OXTU_strtol(t_data, l, ',', t_parsed)));
		t_success = t_parsed;
	}
	if (t_success)
	{
		b = OXTU_max(0, OXTU_min(255, OXTU_strtol(t_data, l, ',', t_parsed)));
		t_success = t_parsed;
	}
	if (t_success)
	{
		a = OXTU_max(0, OXTU_min(255, OXTU_strtol(t_data, l, ',', t_parsed)));
		if (!t_parsed)
		{
			if (p_require_alpha)
				t_success = false;
			else
				a = 255;
		}
	}
	
	if (t_success)
	{
		r_red = r;
		r_green = g;
		r_blue = b;
		r_alpha = a;
	}
	return t_success;
}

void OXTNativeControlColorParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTNativeControlColor& r_output)
{
    uint8_t t_r8, t_g8, t_b8, t_a8;
    OXTColor t_color;
    if (OXTParseRGBA(p_input, false, t_r8, t_g8, t_b8, t_a8))
    {
        r_output . r = (t_r8 << 8) | t_r8;
        r_output . g = (t_g8 << 8) | t_g8;
        r_output . b = (t_b8 << 8) | t_b8;
        r_output . a = (t_a8 << 8) | t_a8;
        return;
    }
    
    if (OXTscreen->parsecolor(p_input, t_color))
    {
        r_output . r = t_color.red;
        r_output . g = t_color.green;
        r_output . b = t_color.blue;
        r_output . a = 0xFFFF;
        return;
    }

    ctxt . LegacyThrow(EE_OBJECT_BADCOLOR);
}

void OXTNativeControlColorFormat(OXTExecContext& ctxt, const OXTNativeControlColor& p_input, OXTStringRef& r_output)
{
    uint16_t t_r, t_g, t_b, t_a;
    t_r = p_input . r >> 8;
    t_g = p_input . g >> 8;
    t_b = p_input . b >> 8;
    t_a = p_input . a >> 8;
    
    if (t_a != 255 && OXTStringFormat(r_output, "%u,%u,%u,%u", t_r, t_g, t_b, t_a))
        return;
    
    if (OXTStringFormat(r_output, "%u,%u,%u", t_r, t_g, t_b))
        return;
    
	ctxt . Throw();
}

void OXTNativeControlColorFree(OXTExecContext& ctxt, OXTNativeControlColor& p_input)
{
}

static OXTExecCustomTypeInfo _kOXTNativeControlColorTypeInfo =
{
	"NativeControl.Color",
	sizeof(OXTNativeControlColor),
	(void *)OXTNativeControlColorParse,
	(void *)OXTNativeControlColorFormat,
	(void *)OXTNativeControlColorFree
};

//////////

void OXTNativeControlDecelerationRateParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTNativeControlDecelerationRate& r_output)
{
    if (OXTStringIsEqualToCString(p_input, "normal", kOXTCompareCaseless))
    {
        r_output . type  = kOXTNativeControlDecelerationRateNormal;
        return;
    }
    else if (OXTStringIsEqualToCString(p_input, "fast", kOXTCompareCaseless))
    {
        r_output . type  = kOXTNativeControlDecelerationRateFast;
        return;
    }
    else if (OXTU_stor8(p_input, r_output . rate))
    {
        r_output . type = kOXTNativeControlDecelerationRateCustom;
        return;
    }
    
    ctxt . LegacyThrow(EE_OBJECT_NAN);
}

void OXTNativeControlDecelerationRateFormat(OXTExecContext& ctxt, const OXTNativeControlDecelerationRate& p_input, OXTStringRef& r_output)
{
    if (OXTStringFormat(r_output, "%f", p_input . rate))
        return;
    
    ctxt . Throw();
        
}

void OXTNativeControlDecelerationRateFree(OXTExecContext& ctxt, OXTNativeControlDecelerationRate& p_input)
{
}

static OXTExecCustomTypeInfo _kOXTNativeControlDecelerationRateTypeInfo =
{
	"NativeControl.DecelerationRate",
	sizeof(OXTNativeControlDecelerationRate),
	(void *)OXTNativeControlDecelerationRateParse,
	(void *)OXTNativeControlDecelerationRateFormat,
	(void *)OXTNativeControlDecelerationRateFree
};

//////////

void OXTNativeControlIndicatorInsetsParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTNativeControlIndicatorInsets& r_output)
{
    if (OXTU_stoi2x4(p_input, r_output . top, r_output . left, r_output . right, r_output . bottom))
        return;
    
    ctxt . LegacyThrow(EE_OBJECT_NAN);
}

void OXTNativeControlIndicatorInsetsFormat(OXTExecContext& ctxt, const OXTNativeControlIndicatorInsets& p_input, OXTStringRef& r_output)
{
    if (!p_input . has_insets)
    {
        r_output = OXTValueRetain(kOXTEmptyString);
        return;
    }
    
    if (OXTStringFormat(r_output, "%d,%d,%d,%d", p_input . top, p_input . left, p_input . right, p_input . bottom))
        return;
    
    ctxt . Throw();
    
}

void OXTNativeControlIndicatorInsetsFree(OXTExecContext& ctxt, OXTNativeControlIndicatorInsets& p_input)
{
}

static OXTExecCustomTypeInfo _kOXTNativeControlIndicatorInsetsTypeInfo =
{
	"NativeControl.IndicatorInsets",
	sizeof(OXTNativeControlIndicatorInsets),
	(void *)OXTNativeControlIndicatorInsetsParse,
	(void *)OXTNativeControlIndicatorInsetsFormat,
	(void *)OXTNativeControlIndicatorInsetsFree
};

//////////

void OXTNativeControlRangeParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTNativeControlRange& r_output)
{
    if (OXTU_stoui4x2(p_input, r_output . start, r_output . length))
        return;
    
    ctxt . LegacyThrow(EE_OBJECT_NAN);
}

void OXTNativeControlRangeFormat(OXTExecContext& ctxt, const OXTNativeControlRange& p_input, OXTStringRef& r_output)
{
    if (OXTStringFormat(r_output, "%d,%d", p_input . start, p_input . length))
        return;
    
    ctxt . Throw();
    
}

void OXTNativeControlRangeFree(OXTExecContext& ctxt, OXTNativeControlRange& p_input)
{
}

static OXTExecCustomTypeInfo _kOXTNativeControlRangeTypeInfo =
{
	"NativeControl.Range",
	sizeof(OXTNativeControlRange),
	(void *)OXTNativeControlRangeParse,
	(void *)OXTNativeControlRangeFormat,
	(void *)OXTNativeControlRangeFree
};

//////////

void OXTNativeControlIdentifierParse(OXTExecContext& ctxt, OXTStringRef p_input, OXTNativeControlIdentifier& r_output)
{
    if (OXTU_stoui4(p_input, r_output . id))
    {
        r_output . type = kOXTNativeControlIdentifierId;
        return;
    }
    
    r_output . type = kOXTNativeControlIdentifierName;
    r_output . name = OXTValueRetain(p_input);
}

void OXTNativeControlIdentifierFormat(OXTExecContext& ctxt, const OXTNativeControlIdentifier& p_input, OXTStringRef& r_output)
{
    if (p_input . type == kOXTNativeControlIdentifierName)
    {
        if (p_input . name != nil)
            r_output = OXTValueRetain(p_input . name);
        else
            r_output = OXTValueRetain(kOXTEmptyString);
        return;
    }
    
    if (OXTStringFormat(r_output, "%d", p_input . id))
        return;
    
    ctxt . Throw();
}

void OXTNativeControlIdentifierFree(OXTExecContext& ctxt, OXTNativeControlIdentifier& p_input)
{
    if (p_input . type == kOXTNativeControlIdentifierName && p_input . name != nil)
        OXTValueRelease(p_input . name);
}

static OXTExecCustomTypeInfo _kOXTNativeControlIdentifierTypeInfo =
{
	"NativeControl.Identifier",
	sizeof(OXTNativeControlIdentifier),
	(void *)OXTNativeControlIdentifierParse,
	(void *)OXTNativeControlIdentifierFormat,
	(void *)OXTNativeControlIdentifierFree
};

//////////

static OXTExecEnumTypeElementInfo _kOXTNativeControlIndicatorStyleElementInfo[] =
{
    { "", kOXTNativeControlIndicatorStyleEmpty, false },
    { "default", kOXTNativeControlIndicatorStyleDefault, false },
    { "white", kOXTNativeControlIndicatorStyleWhite, false },
    { "black", kOXTNativeControlIndicatorStyleBlack, false }
};

static OXTExecEnumTypeInfo _kOXTNativeControlIndicatorStyleTypeInfo =
{
    "NativeControl.IndicatorStyle",
    sizeof(_kOXTNativeControlIndicatorStyleElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
    _kOXTNativeControlIndicatorStyleElementInfo
};

//////////

static OXTExecSetTypeElementInfo _kOXTNativeControlLoadStateElementInfo[] =
{
    { "", kOXTNativeControlLoadStateNone },
	{ "playable", kOXTNativeControlLoadStatePlayable },
	{ "playthrough", kOXTNativeControlLoadStatePlaythroughOK },
	{ "stalled", kOXTNativeControlLoadStateStalled },
};

static OXTExecSetTypeInfo _kOXTNativeControlLoadStateTypeInfo =
{
    "NativeControl.LoadState",
    sizeof(_kOXTNativeControlLoadStateElementInfo) / sizeof(OXTExecSetTypeElementInfo),
    _kOXTNativeControlLoadStateElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTNativeControlPlaybackStateElementInfo[] =
{
    { "", kOXTNativeControlPlaybackStateNone, false },
	{ "stopped", kOXTNativeControlPlaybackStateStopped, false },
	{ "playing", kOXTNativeControlPlaybackStatePlaying, false },
	{ "paused", kOXTNativeControlPlaybackStatePaused, false },
	{ "interrupted", kOXTNativeControlPlaybackStateInterrupted, false },
	{ "seeking forward", kOXTNativeControlPlaybackStateSeekingForward, false },
	{ "seeking backward", kOXTNativeControlPlaybackStateSeekingBackward, false },
};

static OXTExecEnumTypeInfo _kOXTNativeControlPlaybackStateTypeInfo =
{
    "NativeControl.PlaybackState",
    sizeof(_kOXTNativeControlPlaybackStateElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
    _kOXTNativeControlPlaybackStateElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTNativeControlInputCapitalizationTypeElementInfo[] =
{
    {"none", kOXTNativeControlInputCapitalizeNone, false},
    {"words", kOXTNativeControlInputCapitalizeWords, false},
    {"sentences", kOXTNativeControlInputCapitalizeSentences, false},
    {"all characters", kOXTNativeControlInputCapitalizeCharacters, false},
};

static OXTExecEnumTypeInfo _kOXTNativeControlInputCapitalizationTypeTypeInfo =
{
    "NativeControl.InputCapitalizationType",
    sizeof(_kOXTNativeControlInputCapitalizationTypeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
    _kOXTNativeControlInputCapitalizationTypeElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTNativeControlInputAutocorrectionTypeElementInfo[] =
{
    {"default", kOXTNativeControlInputAutocorrectionDefault, false},
    {"no", kOXTNativeControlInputAutocorrectionNo, false},
    {"yes", kOXTNativeControlInputAutocorrectionYes, false},
};

static OXTExecEnumTypeInfo _kOXTNativeControlInputAutocorrectionTypeTypeInfo =
{
    "NativeControl.InputAutocorrectionType",
    sizeof(_kOXTNativeControlInputAutocorrectionTypeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
    _kOXTNativeControlInputAutocorrectionTypeElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTNativeControlInputKeyboardTypeElementInfo[] =
{
    { "default", kOXTNativeControlInputKeyboardTypeDefault, false},
    { "alphabet", kOXTNativeControlInputKeyboardTypeAlphabet, false},
    { "numeric", kOXTNativeControlInputKeyboardTypeNumeric, false},
    { "url", kOXTNativeControlInputKeyboardTypeURL, false},
    { "number", kOXTNativeControlInputKeyboardTypeNumber, false},
    { "phone", kOXTNativeControlInputKeyboardTypePhone, false},
    { "contact", kOXTNativeControlInputKeyboardTypeContact, false},
    { "email", kOXTNativeControlInputKeyboardTypeEmail, false},
    { "decimal", kOXTNativeControlInputKeyboardTypeDecimal, false},
};

static OXTExecEnumTypeInfo _kOXTNativeControlInputKeyboardTypeTypeInfo =
{
    "NativeControl.InputKeyboardType",
    sizeof(_kOXTNativeControlInputKeyboardTypeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
    _kOXTNativeControlInputKeyboardTypeElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTNativeControlInputKeyboardStyleElementInfo[] =
{
    { "default", kOXTNativeControlInputKeyboardStyleDefault, false},
    { "alert", kOXTNativeControlInputKeyboardStyleAlert, false},
};

static OXTExecEnumTypeInfo _kOXTNativeControlInputKeyboardStyleTypeInfo =
{
    "NativeControl.InputKeyboardStyle",
    sizeof(_kOXTNativeControlInputKeyboardStyleElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
    _kOXTNativeControlInputKeyboardStyleElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTNativeControlInputReturnKeyTypeElementInfo[] =
{
	{"default", kOXTNativeControlInputReturnKeyTypeDefault, false},
	{"go", kOXTNativeControlInputReturnKeyTypeGo, false},
	{"next", kOXTNativeControlInputReturnKeyTypeNext, false},
	{"search", kOXTNativeControlInputReturnKeyTypeSearch, false},
	{"send", kOXTNativeControlInputReturnKeyTypeSend, false},
    {"done", kOXTNativeControlInputReturnKeyTypeDone, false},
};

static OXTExecEnumTypeInfo _kOXTNativeControlInputReturnKeyTypeTypeInfo =
{
    "NativeControl.InputReturnKeyType",
    sizeof(_kOXTNativeControlInputReturnKeyTypeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
    _kOXTNativeControlInputReturnKeyTypeElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTNativeControlInputContentTypeElementInfo[] =
{
    { "plain", kOXTNativeControlInputContentTypePlain, false},
    { "password", kOXTNativeControlInputContentTypePassword, false},
};

static OXTExecEnumTypeInfo _kOXTNativeControlInputContentTypeTypeInfo =
{
    "NativeControl.InputContentType",
    sizeof(_kOXTNativeControlInputContentTypeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
    _kOXTNativeControlInputContentTypeElementInfo
};

//////////

static OXTExecSetTypeElementInfo _kOXTNativeControlInputDataDetectorTypeElementInfo[] =
{
    { "none", kOXTNativeControlInputDataDetectorTypeNoneBit },
    { "link", kOXTNativeControlInputDataDetectorTypeWebUrlBit },
    { "address", kOXTNativeControlInputDataDetectorTypeMapAddressBit },
    { "phone number", kOXTNativeControlInputDataDetectorTypePhoneNumberBit },
    { "email", kOXTNativeControlInputDataDetectorTypeEmailAddressBit },
    { "calendar event", kOXTNativeControlInputDataDetectorTypeCalendarEventBit },
    { "all", kOXTNativeControlInputDataDetectorTypeAllBit },
};

static OXTExecSetTypeInfo _kOXTNativeControlInputDataDetectorTypeTypeInfo =
{
    "NativeControl.InputDataDetectorType",
    sizeof(_kOXTNativeControlInputDataDetectorTypeElementInfo) / sizeof(OXTExecSetTypeElementInfo),
    _kOXTNativeControlInputDataDetectorTypeElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTNativeControlInputTextAlignElementInfo[] =
{
    { "center", kOXTNativeControlInputTextAlignCenter, false },
    { "left", kOXTNativeControlInputTextAlignLeft, false },
    { "right", kOXTNativeControlInputTextAlignRight, false },
};

static OXTExecEnumTypeInfo _kOXTNativeControlInputTextAlignTypeInfo =
{
    "NativeControl.InputTextAlign",
    sizeof(_kOXTNativeControlInputTextAlignElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
    _kOXTNativeControlInputTextAlignElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTNativeControlInputVerticalAlignElementInfo[] =
{
    { "center", kOXTNativeControlInputVerticalAlignCenter, false },
    { "top", kOXTNativeControlInputVerticalAlignTop, false },
    { "bottom", kOXTNativeControlInputVerticalAlignBottom, false },
};

static OXTExecEnumTypeInfo _kOXTNativeControlInputVerticalAlignTypeInfo =
{
    "NativeControl.InputVerticalAlign",
    sizeof(_kOXTNativeControlInputVerticalAlignElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
    _kOXTNativeControlInputVerticalAlignElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTNativeControlClearButtonModeElementInfo[] =
{
	{"never", kOXTNativeControlClearButtonModeNever, false},
	{"while editing", kOXTNativeControlClearButtonModeWhileEditing, false},
	{"unless editing", kOXTNativeControlClearButtonModeUnlessEditing, false},
	{"always", kOXTNativeControlClearButtonModeAlways, false},
};

static OXTExecEnumTypeInfo _kOXTNativeControlClearButtonModeTypeInfo =
{
    "NativeControl.ClearButtonMode",
    sizeof(_kOXTNativeControlClearButtonModeElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
    _kOXTNativeControlClearButtonModeElementInfo
};

//////////

static OXTExecEnumTypeElementInfo _kOXTNativeControlBorderStyleElementInfo[] =
{
	{"none", kOXTNativeControlBorderStyleNone, false},
	{"line", kOXTNativeControlBorderStyleLine, false},
	{"bezel", kOXTNativeControlBorderStyleBezel, false},
	{"rounded", kOXTNativeControlBorderStyleRoundedRect, false},
};

static OXTExecEnumTypeInfo _kOXTNativeControlBorderStyleTypeInfo =
{
    "NativeControl.BorderStyle",
    sizeof(_kOXTNativeControlBorderStyleElementInfo) / sizeof(OXTExecEnumTypeElementInfo),
    _kOXTNativeControlBorderStyleElementInfo
};


////////////////////////////////////////////////////////////////////////////////

OXTExecCustomTypeInfo *kOXTNativeControlColorTypeInfo = &_kOXTNativeControlColorTypeInfo;
OXTExecCustomTypeInfo *kOXTNativeControlRangeTypeInfo = &_kOXTNativeControlRangeTypeInfo;
OXTExecCustomTypeInfo *kOXTNativeControlIdentifierTypeInfo = &_kOXTNativeControlIdentifierTypeInfo;

OXTExecCustomTypeInfo *kOXTNativeControlDecelerationRateTypeInfo = &_kOXTNativeControlDecelerationRateTypeInfo;
OXTExecCustomTypeInfo *kOXTNativeControlIndicatorInsetsTypeInfo = &_kOXTNativeControlIndicatorInsetsTypeInfo;
OXTExecEnumTypeInfo *kOXTNativeControlIndicatorStyleTypeInfo = &_kOXTNativeControlIndicatorStyleTypeInfo;

OXTExecEnumTypeInfo *kOXTNativeControlPlaybackStateTypeInfo = &_kOXTNativeControlPlaybackStateTypeInfo;
OXTExecSetTypeInfo *kOXTNativeControlLoadStateTypeInfo = &_kOXTNativeControlLoadStateTypeInfo;

OXTExecEnumTypeInfo *kOXTNativeControlInputCapitalizationTypeTypeInfo = &_kOXTNativeControlInputCapitalizationTypeTypeInfo;
OXTExecEnumTypeInfo *kOXTNativeControlInputAutocorrectionTypeTypeInfo = &_kOXTNativeControlInputAutocorrectionTypeTypeInfo;
OXTExecEnumTypeInfo *kOXTNativeControlInputKeyboardTypeTypeInfo = &_kOXTNativeControlInputKeyboardTypeTypeInfo;
OXTExecEnumTypeInfo *kOXTNativeControlInputKeyboardStyleTypeInfo = &_kOXTNativeControlInputKeyboardStyleTypeInfo;
OXTExecEnumTypeInfo *kOXTNativeControlInputReturnKeyTypeTypeInfo = &_kOXTNativeControlInputReturnKeyTypeTypeInfo;
OXTExecEnumTypeInfo *kOXTNativeControlInputContentTypeTypeInfo = &_kOXTNativeControlInputContentTypeTypeInfo;
OXTExecSetTypeInfo *kOXTNativeControlInputDataDetectorTypeTypeInfo = &_kOXTNativeControlInputDataDetectorTypeTypeInfo;
OXTExecEnumTypeInfo *kOXTNativeControlInputTextAlignTypeInfo = &_kOXTNativeControlInputTextAlignTypeInfo;
OXTExecEnumTypeInfo *kOXTNativeControlInputVerticalAlignTypeInfo = &_kOXTNativeControlInputVerticalAlignTypeInfo;
OXTExecEnumTypeInfo *kOXTNativeControlClearButtonModeTypeInfo = &_kOXTNativeControlClearButtonModeTypeInfo;
OXTExecEnumTypeInfo *kOXTNativeControlBorderStyleTypeInfo = &_kOXTNativeControlBorderStyleTypeInfo;

////////////////////////////////////////////////////////////////////////////////

void OXTNativeControlExecCreateControl(OXTExecContext& ctxt, OXTStringRef p_type_name, OXTStringRef p_control_name)
{
    ctxt . SetTheResultToEmpty();
    
    if (p_control_name != nil)
    {
        // Make sure the name is valid.
        if (OXTStringIsEqualTo(p_control_name, kOXTEmptyString, kOXTCompareCaseless))
            return;
        
        int2 t_integer;
        if (OXTU_stoi2(p_control_name, t_integer))
            return;
    }
    
    if (p_control_name != nil)
    {
        OXTNativeControl *t_control;
        // Make sure a control does not already exist with the name
        if (OXTNativeControl::FindByNameOrId(p_control_name, t_control))
            return;
    }
    
    OXTNativeControlType t_type;
    if (!OXTLookupNativeControlType(p_type_name, (intenum_t&)t_type))
        return;
    
    OXTNativeControl *t_new_control;
    t_new_control = nil;
    if (OXTNativeControl::CreateWithType(t_type, t_new_control))
    {
        t_new_control -> SetOwner(OXTScriptCaller::Get() -> GetObject());
        t_new_control -> SetName(p_control_name);
        ctxt . SetTheResultToNumber(t_new_control -> GetId());
        return;
    }
    else
    {
        if (t_new_control != nil)
            t_new_control -> Delete();
    
        ctxt . SetTheResultToEmpty();
    }
}

void OXTNativeControlExecDeleteControl(OXTExecContext& ctxt, OXTStringRef p_control_name)
{
    OXTNativeControl *t_control;
    if (!OXTNativeControl::FindByNameOrId(p_control_name, t_control))
        return;
    
    t_control -> Delete();
    t_control -> Release();
}

void OXTNativeControlGetTarget(OXTExecContext& ctxt, OXTNativeControlIdentifier& r_target)
{
	OXTNativeControl *t_target;
	t_target = OXTNativeControl::CurrentTarget();
	if (t_target != nil)
	{
        OXTAutoStringRef t_name;
        t_target -> GetName(&t_name);
		if (!OXTStringIsEmpty(*t_name))
        {
            r_target . type = kOXTNativeControlIdentifierName;
			t_target -> GetName(ctxt, r_target . name);
        }
		else
        {
            r_target . type = kOXTNativeControlIdentifierId;
            t_target -> GetId(ctxt, r_target . id);
        }
	}
	else
    {
        r_target . type = kOXTNativeControlIdentifierName;
        // SN-2014-03-25: [[ Bug 11981 ]] calling mobileControlTarget () crashes the application
        r_target . name = nil;
    }
}

////////////////////////////////////////////////////////////////////////////////

static OXTPropertyInfo *lookup_control_property(const OXTObjectPropertyTable *p_table, Properties p_which)
{
	for(uindex_t i = 0; i < p_table -> size; i++)
		if (p_table -> table[i] . property == p_which)
			return &p_table -> table[i];
	
	if (p_table -> parent != nil)
		return lookup_control_property(p_table -> parent, p_which);
	
	return nil;
}

void OXTNativeControlExecGet(OXTExecContext& ctxt, OXTStringRef p_control_name, OXTStringRef p_property_name, OXTValueRef& r_result)
{
    OXTNativeControl *t_native_control;
    if (!OXTNativeControl::FindByNameOrId(p_control_name, t_native_control))
        return;
    
    Properties t_property;
    if (!OXTLookupNativeControlProperty(p_property_name, (intenum_t&)t_property))
        return;

    OXTPropertyInfo *t_info;
    t_info = lookup_control_property(t_native_control -> getpropertytable(), t_property);
    
    if (t_info != nil && t_info -> getter == nil)
    {
        ctxt . LegacyThrow(EE_OBJECT_GETNOPROP);
        return;
    }
    
    if (t_info != nil)
    {
        OXTNativeControlPtr t_control;
        t_control . control = t_native_control;

		OXTExecValue t_value;
        OXTExecFetchProperty(ctxt, t_info, &t_control, t_value);
		OXTExecTypeConvertAndReleaseAlways(ctxt, t_value . type, &t_value, kOXTExecValueTypeValueRef, &r_result);
    }
}

void OXTNativeControlExecSet(OXTExecContext& ctxt, OXTStringRef p_control_name, OXTStringRef p_property_name, OXTValueRef p_value)
{
    OXTNativeControl *t_native_control;
    if (!OXTNativeControl::FindByNameOrId(p_control_name, t_native_control))
        return;
    
    Properties t_property;
    if (!OXTLookupNativeControlProperty(p_property_name, (intenum_t&)t_property))
        return;
    
    OXTPropertyInfo *t_info;
    t_info = lookup_control_property(t_native_control -> getpropertytable(), t_property);
    
    if (t_info != nil && t_info -> setter == nil)
    {
        ctxt . LegacyThrow(EE_OBJECT_SETNOPROP);
        return;
    }
    
    if (t_info != nil)
	{
        OXTValueRetain(p_value);
		OXTNativeControlPtr t_control;
		t_control . control = t_native_control;

		OXTExecValue t_value;   
		OXTExecValueTraits<OXTValueRef>::set(t_value, p_value);

        OXTExecStoreProperty(ctxt, t_info, &t_control, t_value);
    }		
}

static OXTNativeControlActionInfo *lookup_control_action(const OXTNativeControlActionTable *p_table, OXTNativeControlAction p_which)
{
	for(uindex_t i = 0; i < p_table -> size; i++)
		if (p_table -> table[i] . action == p_which)
			return &p_table -> table[i];
	
	if (p_table -> parent != nil)
		return lookup_control_action(p_table -> parent, p_which);
	
	return nil;
}

void _OXTNativeControlDo(OXTExecContext &ctxt, OXTNativeControlPtr *p_control, OXTNativeControlActionInfo *p_info, OXTValueRef *p_arguments, uindex_t p_argument_count)
{
	switch (p_info -> signature)
	{
		// no params
		case kOXTNativeControlActionSignature_Void:
		{
			((void(*)(OXTExecContext&, OXTNativeControlPtr*))p_info -> exec_method)(ctxt, p_control);
			return;
		}
		
		// single string param
		case kOXTNativeControlActionSignature_String:
		if (p_argument_count == 1)
		{
			// SN-2014-11-20: [[ Bug 14062 ]] Convert the argument (that could for example be a NameRef
			OXTAutoStringRef t_string;
			if (!ctxt . ConvertToString(p_arguments[0], &t_string))
			break;
			
			((void(*)(OXTExecContext&, OXTNativeControlPtr*, OXTStringRef))p_info -> exec_method)(ctxt, p_control, *t_string);
			return;
		}
		break;
            
        // optional integer param
		case kOXTNativeControlActionSignature_OptInteger:
        {
            integer_t *t_value_ptr;
            integer_t t_value;
            if (p_argument_count == 1)
            {
                if (!ctxt . ConvertToInteger(p_arguments[0], t_value))
                    break;
                t_value_ptr = &t_value;
            }
            else
                t_value_ptr = nil;
                
            ((void(*)(OXTExecContext&, OXTNativeControlPtr*, integer_t *))p_info -> exec_method)(ctxt, p_control, t_value_ptr);
            return;
        }
        break;
            
		
		// double string param
		case kOXTNativeControlActionSignature_String_String:
		if (p_argument_count == 2)
		{
			OXTAutoStringRef t_url;
			OXTAutoStringRef t_text;
			
			// SN-2014-11-20: [[ Bug 14062 ]] Convert the arguments (that could for example be a NameRef)
			if (!ctxt . ConvertToString(p_arguments[0], &t_url)
				|| !ctxt . ConvertToString(p_arguments[1], &t_text))
			break;
			
			((void(*)(OXTExecContext&, OXTNativeControlPtr*, OXTStringRef, OXTStringRef))p_info -> exec_method)(ctxt, p_control, *t_url, *t_text);
			return;
		}
		break;
		
		// double integer param
		case kOXTNativeControlActionSignature_Integer_Integer:
		if (p_argument_count == 2)
		{
			integer_t t_start;
			integer_t t_end;
			// SN-2014-11-20: [[ Bug 14062 ]] Convert the argument (that could for example be a NameRef)
			if (!ctxt . ConvertToInteger(p_arguments[0], t_start)
				|| !ctxt . ConvertToInteger(p_arguments[1], t_end))
			break;
			
			((void(*)(OXTExecContext&, OXTNativeControlPtr*, integer_t, integer_t))p_info -> exec_method)(ctxt, p_control, t_start, t_end);
			return;
		}
		break;
		//other
		case kOXTNativeControlActionSignature_Integer_OptInteger_OptInteger:
		{
			integer_t t_time;
			// SN-2014-11-20: [[ Bug 14062 ]] Convert the argument (that could for example be a NameRef)
			if (ctxt . ConvertToInteger(p_arguments[0], t_time))
			{
				if (p_argument_count == 1)
				{
					((void(*)(OXTExecContext&, OXTNativeControlPtr*, integer_t, integer_t*, integer_t*))p_info -> exec_method)(ctxt, p_control, t_time, nil, nil);
					return;
				}
				else if (p_argument_count == 3)
				{
					integer_t t_max_width;
					integer_t t_max_height;
					// SN-2014-11-20: [[ Bug 14062 ]] Convert the arguments (that could for example be a NameRef)
					if (ctxt . ConvertToInteger(p_arguments[1], t_max_width) && ctxt . ConvertToInteger(p_arguments[2], t_max_height))
					{
						((void(*)(OXTExecContext&, OXTNativeControlPtr*, integer_t, integer_t*, integer_t*))p_info -> exec_method)(ctxt, p_control, t_time, &t_max_width, &t_max_height);
						return;
					}
				}
			}
		}
		break;

        default:
            if (OXTPerformNativeControlAction((intenum_t)p_info -> action, p_control, p_arguments, p_argument_count))
                return;
            break;
	}
	ctxt . Throw();
}

void OXTNativeControlExecDo(OXTExecContext& ctxt, OXTStringRef p_control_name, OXTStringRef p_action_name, OXTValueRef *p_arguments, uindex_t p_argument_count)
{
	OXTNativeControl *t_native_control;
	if (!OXTNativeControl::FindByNameOrId(p_control_name, t_native_control))
		return;
	
	OXTNativeControlAction t_action;
    if (!OXTLookupNativeControlAction(p_action_name, (intenum_t&)t_action))
		return;
	
	OXTNativeControlActionInfo *t_info;
	t_info = lookup_control_action(t_native_control -> getactiontable(), t_action);
	if (t_info != nil)
	{
		OXTNativeControlPtr t_control;
		t_control . control = t_native_control;
		
		_OXTNativeControlDo(ctxt, &t_control, t_info, p_arguments, p_argument_count);
	}
}
