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

#include "oxterror.h"

#include "printer.h"
#include "globals.h"
#include "dispatch.h"
#include "stack.h"
#include "image.h"
#include "player.h"
#include "param.h"
#include "eventqueue.h"
#include "osspec.h"
#include "exec.h"


#include <jni.h>
#include "mblandroidjava.h"
#include "mblandroidcontrol.h"
#include "mblandroidutil.h"
#include "mblnames.h"

////////////////////////////////////////////////////////////////////////////////

bool OXTParseParameters(OXTParameter*& p_parameters, const char *p_format, ...);

////////////////////////////////////////////////////////////////////////////////

typedef enum
{
    kOXTInputCapitalizeNone = 0,
    kOXTInputCapitalizeCharacters = 0x1000,
    kOXTInputCapitalizeWords = 0x2000,
    kOXTInputCapitalizeSentences = 0x4000,
} OXTInputCapitalizationType;

typedef enum
{
    kOXTInputAutocorrectionNo,
    kOXTInputAutocorrectionYes,
    kOXTInputAutocorrectionDefault = kOXTInputAutocorrectionYes,
} OXTInputAutocorrectionType;

typedef enum
{
    kOXTInputKeyboardTypeAlphabet = 0x1, // TYPE_CLASS_TEXT
    kOXTInputKeyboardTypeNumeric = (0x2 | 0x1000 | 0x2000), // TYPE_CLASS_NUMBER | TYPE_NUMBER_FLAG_SIGNED | TYPE_NUMBER_FLAG_DECIMAL
    kOXTInputKeyboardTypeURL = (0x1 | 0x10), // TYPE_CLASS_TEXT | TYPE_TEXT_VARIATION_URI
    kOXTInputKeyboardTypeNumber = 0x2, // TYPE_CLASS_NUMBER
    kOXTInputKeyboardTypePhone = 0x3, // TYPE_CLASS_PHONE
    kOXTInputKeyboardTypeContact = (0x1 | 0x60), // TYPE_CLASS_TEXT | TYPE_TEXT_VARIATION_PERSON_NAME
    kOXTInputKeyboardTypeEmail = (0x1 | 0x20), // TYPE_CLASS_TEXT | TYPE_TEXT_VARIATION_EMAIL_ADDRESS
    kOXTInputKeyboardTypeDecimal = kOXTInputKeyboardTypeNumeric,
    kOXTInputKeyboardTypeDefault = kOXTInputKeyboardTypeAlphabet,
} OXTInputKeyboardType;

typedef enum
{
    kOXTInputReturnKeyTypeDefault = 0x0, // IME_ACTION_UNSPECIFIED
    kOXTInputReturnKeyTypeGo = 0x2, // IME_ACTION_GO
    kOXTInputReturnKeyTypeNext = 0x5, // IME_ACTION_NEXT
    kOXTInputReturnKeyTypeSearch = 0x3, // IME_ACTION_SEARCH
    kOXTInputReturnKeyTypeSend = 0x4, // IME_ACTION_SEND
    kOXTInputReturnKeyTypeDone = 0x6, // IME_ACTION_DONE
} OXTInputReturnKeyType;

typedef enum
{
    kOXTInputContentTypePlain,
    kOXTInputContentTypePassword,
} OXTInputContentType;

typedef enum
{
    kOXTInputDataTypeWebUrl = 0x1,
    kOXTInputDataTypeEmailAddress = 0x2,
    kOXTInputDataTypePhoneNumber = 0x4,
    kOXTInputDataTypeMapAddress = 0x8,
    kOXTInputDataTypeAll = (0x1 | 0x2 | 0x4 | 0x8)
} OXTInputDataType;

typedef enum
{
    kOXTInputTextAlignCenter = 0x1,
    kOXTInputTextAlignLeft = 0x3,
    kOXTInputTextAlignRight = 0x5,
} OXTInputTextAlign;

typedef enum
{
	kOXTInputVerticalAlignCenter = 0x10,
	kOXTInputVerticalAlignTop = 0x30,
	kOXTInputVerticalAlignBottom = 0x50,
} OXTInputVerticalAlign;

////////////////////////////////////////////////////////////////////////////////

class OXTAndroidInputControl: public OXTAndroidControl
{
protected:
	static OXTPropertyInfo kProperties[];
	static OXTObjectPropertyTable kPropertyTable;
    static OXTNativeControlActionInfo kActions[];
	static OXTNativeControlActionTable kActionTable;

public:
    OXTAndroidInputControl(void);
    
	virtual OXTNativeControlType GetType(void);
    virtual const OXTObjectPropertyTable *getpropertytable(void) const { return &kPropertyTable; }
    virtual const OXTNativeControlActionTable *getactiontable(void) const { return &kActionTable; }
    
    void SetMultiLine(bool p_multiline);
    
    void SetMultiLine(OXTExecContext& ctxt, bool p_multiline);
    void SetText(OXTExecContext& ctxt, OXTStringRef p_string);
    void SetTextColor(OXTExecContext& ctxt, const OXTNativeControlColor& p_color);
    void SetTextSize(OXTExecContext& ctxt, uinteger_t p_size);
    void SetTextAlign(OXTExecContext& ctxt, OXTNativeControlInputTextAlign p_align);
    void SetVerticalTextAlign(OXTExecContext& ctxt, OXTNativeControlInputVerticalAlign p_align);
    void SetEnabled(OXTExecContext& ctxt, bool p_value);
	void SetEditable(OXTExecContext& ctxt, bool p_value);
    void SetAutoCapitalizationType(OXTExecContext& ctxt, OXTNativeControlInputCapitalizationType p_type);
    void SetAutoCorrectionType(OXTExecContext& ctxt, OXTNativeControlInputAutocorrectionType p_type);
    void SetKeyboardType(OXTExecContext& ctxt, OXTNativeControlInputKeyboardType p_type);
    void SetReturnKey(OXTExecContext& ctxt, OXTNativeControlInputReturnKeyType p_key);
    void SetContentType(OXTExecContext& ctxt, OXTNativeControlInputContentType p_type);
    void SetScrollingEnabled(OXTExecContext& ctxt, bool p_value);
    void SetDataDetectorTypes(OXTExecContext& ctxt, OXTNativeControlInputDataDetectorType p_type);
    void SetSelectedRange(OXTExecContext& ctxt, const OXTNativeControlRange& p_range);
    
    void GetMultiLine(OXTExecContext& ctxt, bool& r_multiline);
    void GetText(OXTExecContext& ctxt, OXTStringRef& r_string);
    void GetTextColor(OXTExecContext& ctxt, OXTNativeControlColor& r_color);
    void GetTextSize(OXTExecContext& ctxt, uinteger_t& r_size);
    void GetTextAlign(OXTExecContext& ctxt, OXTNativeControlInputTextAlign& r_align);
    void GetVerticalTextAlign(OXTExecContext& ctxt, OXTNativeControlInputVerticalAlign& r_align);
    void GetEnabled(OXTExecContext& ctxt, bool& r_value);
	void GetEditable(OXTExecContext& ctxt, bool& r_value);
    void GetAutoCapitalizationType(OXTExecContext& ctxt, OXTNativeControlInputCapitalizationType& r_type);
    void GetAutoCorrectionType(OXTExecContext& ctxt, OXTNativeControlInputAutocorrectionType& r_type);
    void GetKeyboardType(OXTExecContext& ctxt, OXTNativeControlInputKeyboardType& r_type);
    void GetReturnKey(OXTExecContext& ctxt, OXTNativeControlInputReturnKeyType& r_key);
    void GetContentType(OXTExecContext& ctxt, OXTNativeControlInputContentType& r_type);
    void GetScrollingEnabled(OXTExecContext& ctxt, bool& r_value);
    void GetDataDetectorTypes(OXTExecContext& ctxt, OXTNativeControlInputDataDetectorType& r_type);
    void GetSelectedRange(OXTExecContext& ctxt, OXTNativeControlRange& r_range);
    
	// Input-specific actions
	void ExecFocus(OXTExecContext& ctxt);
    
protected:
    virtual ~OXTAndroidInputControl(void);
    virtual jobject CreateView(void);
    virtual void DeleteView(jobject view);
    
private:
    bool m_is_multiline;
};

////////////////////////////////////////////////////////////////////////////////

OXTPropertyInfo OXTAndroidInputControl::kProperties[] =
{
    DEFINE_RW_CTRL_PROPERTY(P_MULTI_LINE, Bool, OXTAndroidInputControl, MultiLine)
    DEFINE_RW_CTRL_PROPERTY(P_TEXT, String, OXTAndroidInputControl, Text)
    DEFINE_RW_CTRL_PROPERTY(P_UNICODE_TEXT, String, OXTAndroidInputControl, Text)
    DEFINE_RW_CTRL_CUSTOM_PROPERTY(P_TEXT_COLOR, NativeControlColor, OXTAndroidInputControl, TextColor)
    DEFINE_RW_CTRL_PROPERTY(P_FONT_SIZE, UInt32, OXTAndroidInputControl, TextSize)
    DEFINE_RW_CTRL_ENUM_PROPERTY(P_TEXT_ALIGN, NativeControlInputTextAlign, OXTAndroidInputControl, TextAlign)
    DEFINE_RW_CTRL_PROPERTY(P_ENABLED, Bool, OXTAndroidInputControl, Enabled)
    DEFINE_RW_CTRL_PROPERTY(P_EDITABLE, Bool, OXTAndroidInputControl, Editable)
    DEFINE_RW_CTRL_ENUM_PROPERTY(P_AUTO_CAPITALIZATION_TYPE, NativeControlInputCapitalizationType, OXTAndroidInputControl, AutoCapitalizationType)
    DEFINE_RW_CTRL_ENUM_PROPERTY(P_AUTOCORRECTION_TYPE, NativeControlInputAutocorrectionType, OXTAndroidInputControl, AutoCorrectionType)
    DEFINE_RW_CTRL_ENUM_PROPERTY(P_KEYBOARD_TYPE, NativeControlInputKeyboardType, OXTAndroidInputControl, KeyboardType)
    DEFINE_RW_CTRL_ENUM_PROPERTY(P_RETURN_KEY_TYPE, NativeControlInputReturnKeyType, OXTAndroidInputControl, ReturnKey)
    DEFINE_RW_CTRL_ENUM_PROPERTY(P_CONTENT_TYPE, NativeControlInputContentType, OXTAndroidInputControl, ContentType)
    DEFINE_RW_CTRL_PROPERTY(P_SCROLLING_ENABLED, Bool, OXTAndroidInputControl, ScrollingEnabled)
    DEFINE_RW_CTRL_SET_PROPERTY(P_DATA_DETECTOR_TYPES, NativeControlInputDataDetectorType, OXTAndroidInputControl, DataDetectorTypes)
    DEFINE_RW_CTRL_CUSTOM_PROPERTY(P_SELECTED_RANGE, NativeControlRange, OXTAndroidInputControl, SelectedRange)
};

OXTObjectPropertyTable OXTAndroidInputControl::kPropertyTable =
{
	&OXTAndroidControl::kPropertyTable,
	sizeof(kProperties) / sizeof(kProperties[0]),
	&kProperties[0],
	nil,
};

////////////////////////////////////////////////////////////////////////////////

OXTNativeControlActionInfo OXTAndroidInputControl::kActions[] =
{
    DEFINE_CTRL_EXEC_METHOD(Focus, Void, OXTAndroidInputControl, Focus)
};

OXTNativeControlActionTable OXTAndroidInputControl::kActionTable =
{
    &OXTAndroidControl::kActionTable,
    sizeof(kActions) / sizeof(kActions[0]),
    &kActions[0],
};

////////////////////////////////////////////////////////////////////////////////

OXTAndroidInputControl::OXTAndroidInputControl(void)
{
    m_is_multiline = true;
}

OXTAndroidInputControl::~OXTAndroidInputControl(void)
{
    
}

OXTNativeControlType OXTAndroidInputControl::GetType(void)
{
    return m_is_multiline ? kOXTNativeControlTypeMultiLineInput : kOXTNativeControlTypeInput;
}

void OXTAndroidInputControl::SetMultiLine(bool p_multiline)
{
    jobject t_view = GetView();
    
    m_is_multiline = p_multiline;
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "setMultiLine", "vb", nil, p_multiline);
}

void OXTAndroidInputControl::SetMultiLine(OXTExecContext& ctxt, bool p_multiline)
{
    jobject t_view = GetView();
    
    m_is_multiline = p_multiline;
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "setMultiLine", "vb", nil, p_multiline);
}

void OXTAndroidInputControl::SetText(OXTExecContext& ctxt, OXTStringRef p_string)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "setText", "vx", nil, p_string);
}

void OXTAndroidInputControl::SetTextColor(OXTExecContext& ctxt, const OXTNativeControlColor& p_color)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "setTextColor", "viiii", nil, p_color . r >> 8, p_color . g >> 8, p_color . b >> 8, p_color . a >> 8);
}

void OXTAndroidInputControl::SetTextSize(OXTExecContext& ctxt, uinteger_t p_size)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "setTextSize", "vi", nil, p_size);
}

void OXTAndroidInputControl::SetTextAlign(OXTExecContext& ctxt, OXTNativeControlInputTextAlign p_align)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
    {
        OXTInputTextAlign t_align;
        
        switch (p_align)
        {
            case kOXTNativeControlInputTextAlignCenter:
                t_align = kOXTInputTextAlignCenter;
                break;
            case kOXTNativeControlInputTextAlignLeft:
                t_align = kOXTInputTextAlignLeft;
                break;
            case kOXTNativeControlInputTextAlignRight:
                t_align = kOXTInputTextAlignRight;
                break;
        }
        
        OXTAndroidObjectRemoteCall(t_view, "setTextAlign", "vi", nil, t_align);
    }
}

void OXTAndroidInputControl::SetVerticalTextAlign(OXTExecContext& ctxt, OXTNativeControlInputVerticalAlign p_align)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
    {
        OXTInputVerticalAlign t_align;
        
        switch (p_align)
        {
            case kOXTNativeControlInputVerticalAlignCenter:
                t_align = kOXTInputVerticalAlignCenter;
                break;
            case kOXTNativeControlInputVerticalAlignTop:
                t_align = kOXTInputVerticalAlignTop;
                break;
            case kOXTNativeControlInputVerticalAlignBottom:
                t_align = kOXTInputVerticalAlignBottom;
                break;
        }
        
        OXTAndroidObjectRemoteCall(t_view, "setVerticalAlign", "vi", nil, t_align);
    }
}

void OXTAndroidInputControl::SetEnabled(OXTExecContext& ctxt, bool p_value)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "setEnabled", "vb", nil, p_value);
}

// PM-2015-01-14: [[ Bug 16704 ]] Allow a non-editable multiline fld to be scrolled
void OXTAndroidInputControl::SetEditable(OXTExecContext& ctxt, bool p_value)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "setEditable", "vb", nil, p_value);
}


void OXTAndroidInputControl::SetAutoCapitalizationType(OXTExecContext& ctxt, OXTNativeControlInputCapitalizationType p_type)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
    {
        OXTInputCapitalizationType t_type;
        switch (p_type)
        {
            case kOXTNativeControlInputCapitalizeNone:
                t_type = kOXTInputCapitalizeNone;
                break;
            case kOXTNativeControlInputCapitalizeWords:
                t_type = kOXTInputCapitalizeWords;
                break;
            case kOXTNativeControlInputCapitalizeSentences:
                t_type = kOXTInputCapitalizeSentences;
                break;
            case kOXTNativeControlInputCapitalizeCharacters:
                t_type = kOXTInputCapitalizeCharacters;
                break;
        }
        OXTAndroidObjectRemoteCall(t_view, "setCapitalization", "vi", nil, t_type);
    }
}

void OXTAndroidInputControl::SetAutoCorrectionType(OXTExecContext& ctxt, OXTNativeControlInputAutocorrectionType p_type)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
    {
        bool t_autocorrect;
        t_autocorrect = p_type != kOXTNativeControlInputAutocorrectionNo;
        OXTAndroidObjectRemoteCall(t_view, "setAutocorrect", "vb", nil, t_autocorrect);
    }
}

void OXTAndroidInputControl::SetKeyboardType(OXTExecContext& ctxt, OXTNativeControlInputKeyboardType p_type)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
    {
        OXTInputKeyboardType t_type;
        switch (p_type)
        {
            case kOXTNativeControlInputKeyboardTypeDefault:
            case kOXTNativeControlInputKeyboardTypeAlphabet:
                t_type = kOXTInputKeyboardTypeAlphabet;
                break;
            case kOXTNativeControlInputKeyboardTypeDecimal:
            case kOXTNativeControlInputKeyboardTypeNumeric:
                t_type = kOXTInputKeyboardTypeNumeric;
                break;
            case kOXTNativeControlInputKeyboardTypeURL:
                t_type = kOXTInputKeyboardTypeURL;
                break;
            case kOXTNativeControlInputKeyboardTypeNumber:
                t_type = kOXTInputKeyboardTypeNumber;
                break;
            case kOXTNativeControlInputKeyboardTypePhone:
                t_type = kOXTInputKeyboardTypePhone;
                break;
            case kOXTNativeControlInputKeyboardTypeContact:
                t_type = kOXTInputKeyboardTypeContact;
                break;
            case kOXTNativeControlInputKeyboardTypeEmail:
                t_type = kOXTInputKeyboardTypeEmail;
                break;
        }
        OXTAndroidObjectRemoteCall(t_view, "setKeyboardType", "vi", nil, t_type);
    }
}

void OXTAndroidInputControl::SetReturnKey(OXTExecContext& ctxt, OXTNativeControlInputReturnKeyType p_key)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
    {
        // OXT-Beyond: Android has no key for some of the kinds (google, join,
        // route, yahoo, emergency call): those show the default key.
        OXTInputReturnKeyType t_type = kOXTInputReturnKeyTypeDefault;
        switch (p_key)
        {
            case kOXTNativeControlInputReturnKeyTypeDefault:
                t_type = kOXTInputReturnKeyTypeDefault;
                break;
            case kOXTNativeControlInputReturnKeyTypeGo:
                t_type = kOXTInputReturnKeyTypeGo;
                break;
            case kOXTNativeControlInputReturnKeyTypeNext:
                t_type = kOXTInputReturnKeyTypeNext;
                break;
            case kOXTNativeControlInputReturnKeyTypeSearch:
                t_type = kOXTInputReturnKeyTypeSearch;
                break;
            case kOXTNativeControlInputReturnKeyTypeSend:
                t_type = kOXTInputReturnKeyTypeSend;
                break;
            case kOXTNativeControlInputReturnKeyTypeDone:
                t_type = kOXTInputReturnKeyTypeDone;
                break;
            default:
                break;
        }
        OXTAndroidObjectRemoteCall(t_view, "setReturnKeyType", "vix", nil, t_type, kOXTEmptyString);
    }
}

void OXTAndroidInputControl::SetContentType(OXTExecContext& ctxt, OXTNativeControlInputContentType p_type)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
    {
        bool t_is_password;
        t_is_password = p_type == kOXTNativeControlInputContentTypePassword;
     
        OXTAndroidObjectRemoteCall(t_view, "setIsPassword", "vb", nil, t_is_password);
    }
}

void OXTAndroidInputControl::SetScrollingEnabled(OXTExecContext& ctxt, bool p_value)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "setScrollingEnabled", "vb", nil, p_value);
}

void OXTAndroidInputControl::SetDataDetectorTypes(OXTExecContext& ctxt, OXTNativeControlInputDataDetectorType p_type)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
    {
        uint32_t t_type;
        t_type = 0;
        
        if (p_type & kOXTNativeControlInputDataDetectorTypeAll)
            t_type |= kOXTInputDataTypeAll;
        if (p_type & kOXTNativeControlInputDataDetectorTypeWebUrl)
            t_type |= kOXTInputDataTypeWebUrl;
        if (p_type & kOXTNativeControlInputDataDetectorTypeMapAddress)
            t_type |= kOXTInputDataTypeMapAddress;
        if (p_type & kOXTNativeControlInputDataDetectorTypePhoneNumber)
            t_type |= kOXTInputDataTypePhoneNumber;
        if (p_type & kOXTNativeControlInputDataDetectorTypeEmailAddress)
            t_type |= kOXTInputDataTypeEmailAddress;

        OXTAndroidObjectRemoteCall(t_view, "setDataDetectorTypes", "vi", nil, t_type);
    }
}

void OXTAndroidInputControl::SetSelectedRange(OXTExecContext& ctxt, const OXTNativeControlRange& p_range)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "setSelectedRange", "vii", nil, p_range . start, p_range . length);
}

void OXTAndroidInputControl::GetMultiLine(OXTExecContext& ctxt, bool& r_multiline)
{
    jobject t_view = GetView();

    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "getMultiLine", "b", &r_multiline);
}

void OXTAndroidInputControl::GetText(OXTExecContext& ctxt, OXTStringRef& r_string)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "getText", "x", &r_string);
    else
        r_string = OXTValueRetain(kOXTEmptyString);
}

void OXTAndroidInputControl::GetTextColor(OXTExecContext& ctxt, OXTNativeControlColor& r_color)
{
    jobject t_view;
    t_view = GetView();
    int32_t t_color = 0;

    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "getTextColor", "i", &t_color);
    
    OXTJavaColorToComponents(t_color, r_color . r, r_color . g, r_color . b, r_color . a);
}

void OXTAndroidInputControl::GetTextSize(OXTExecContext& ctxt, uinteger_t& r_size)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "getTextSize", "i", &r_size);
    else
        r_size = 0;
}

void OXTAndroidInputControl::GetTextAlign(OXTExecContext& ctxt, OXTNativeControlInputTextAlign& r_align)
{
    jobject t_view;
    t_view = GetView();
    
    OXTInputTextAlign t_align;
    // Default to the switch's default
    t_align = kOXTInputTextAlignLeft;
    
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "getTextAlign", "v", &t_align);
        
    switch (t_align)
    {
        case kOXTInputTextAlignCenter:
            r_align = kOXTNativeControlInputTextAlignCenter;
            return;
        case kOXTInputTextAlignRight:
            r_align = kOXTNativeControlInputTextAlignRight;
            return;
        case kOXTInputTextAlignLeft:
        default:
            r_align = kOXTNativeControlInputTextAlignLeft;
            return;
    }
}

void OXTAndroidInputControl::GetVerticalTextAlign(OXTExecContext& ctxt, OXTNativeControlInputVerticalAlign& r_align)
{
    jobject t_view;
    t_view = GetView();
    
    OXTInputVerticalAlign t_align;
    // Default to the switch's default
    t_align = kOXTInputVerticalAlignCenter;
    
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "getVerticalAlign", "i", &t_align);
        
    switch (t_align)
    {
        case kOXTInputVerticalAlignTop:
            r_align = kOXTNativeControlInputVerticalAlignTop;
            return;
        case kOXTInputVerticalAlignBottom:
            r_align = kOXTNativeControlInputVerticalAlignBottom;
            return;
        case kOXTInputVerticalAlignCenter:
        default:
            r_align = kOXTNativeControlInputVerticalAlignCenter;
            return;
    }
}

void OXTAndroidInputControl::GetEnabled(OXTExecContext& ctxt, bool& r_value)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "getEnabled", "b", &r_value);
    else
        r_value = false;
}

void OXTAndroidInputControl::GetEditable(OXTExecContext& ctxt, bool& r_value)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "getEditable", "b", &r_value);
    else
        r_value = false;
}

void OXTAndroidInputControl::GetAutoCapitalizationType(OXTExecContext& ctxt, OXTNativeControlInputCapitalizationType& r_type)
{
    jobject t_view;
    t_view = GetView();
    
    OXTInputCapitalizationType t_type;
    // Default to the switch default
    t_type = kOXTInputCapitalizeNone;
    
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "getCapitalization", "i", &t_type);

    switch (t_type)
    {
        case kOXTInputCapitalizeWords:
            r_type = kOXTNativeControlInputCapitalizeWords;
            return;
        case kOXTInputCapitalizeSentences:
            r_type = kOXTNativeControlInputCapitalizeSentences;
            return;
        case kOXTInputCapitalizeCharacters:
            r_type = kOXTNativeControlInputCapitalizeCharacters;
            return;
        case kOXTInputCapitalizeNone:
        default:
            r_type = kOXTNativeControlInputCapitalizeNone;
            return;
    }
}

void OXTAndroidInputControl::GetAutoCorrectionType(OXTExecContext& ctxt, OXTNativeControlInputAutocorrectionType& r_type)
{
    jobject t_view;
    t_view = GetView();

    bool t_autocorrect = true;
    
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "getAutocorrect", "b", &t_autocorrect);
    
    r_type = t_autocorrect ? kOXTNativeControlInputAutocorrectionYes : kOXTNativeControlInputAutocorrectionNo;
}

void OXTAndroidInputControl::GetKeyboardType(OXTExecContext& ctxt, OXTNativeControlInputKeyboardType& r_type)
{
    jobject t_view;
    t_view = GetView();

    OXTInputKeyboardType t_type;
    // Default to the switch's default
    t_type = kOXTInputKeyboardTypeDefault;
    
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "getKeyboardType", "v", &t_type);

    switch (t_type)
    {
        case kOXTInputKeyboardTypeNumeric:
            r_type = kOXTNativeControlInputKeyboardTypeNumeric;
            return;
        case kOXTInputKeyboardTypeURL:
            r_type = kOXTNativeControlInputKeyboardTypeURL;
            return;
        case kOXTInputKeyboardTypeNumber:
            r_type = kOXTNativeControlInputKeyboardTypeNumber;
            return;
        case kOXTInputKeyboardTypePhone:
            r_type = kOXTNativeControlInputKeyboardTypePhone;
            return;
        case kOXTInputKeyboardTypeContact:
            r_type = kOXTNativeControlInputKeyboardTypeContact;
            return;
        case kOXTInputKeyboardTypeEmail:
            r_type = kOXTNativeControlInputKeyboardTypeEmail;
            return;
        case kOXTInputKeyboardTypeAlphabet:
        default:
            r_type = kOXTNativeControlInputKeyboardTypeAlphabet;
            return;
    }
}

void OXTAndroidInputControl::GetReturnKey(OXTExecContext& ctxt, OXTNativeControlInputReturnKeyType& r_type)
{
    jobject t_view;
    t_view = GetView();

    OXTInputReturnKeyType t_type;
    // Default to the switch's default
    t_type = kOXTInputReturnKeyTypeDefault;
    
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "getReturnKeyType", "i", &t_type);
    
    switch (t_type)
    {
        case kOXTInputReturnKeyTypeGo:
            r_type = kOXTNativeControlInputReturnKeyTypeGo;
            break;
        case kOXTInputReturnKeyTypeNext:
            r_type = kOXTNativeControlInputReturnKeyTypeNext;
            break;
        case kOXTInputReturnKeyTypeSearch:
            r_type = kOXTNativeControlInputReturnKeyTypeSearch;
            break;
        case kOXTInputReturnKeyTypeSend:
            r_type = kOXTNativeControlInputReturnKeyTypeSend;
            break;
        case kOXTInputReturnKeyTypeDone:
            r_type = kOXTNativeControlInputReturnKeyTypeDone;
            break;
        case kOXTInputReturnKeyTypeDefault:
        default:
            r_type = kOXTNativeControlInputReturnKeyTypeDefault;
            break;
    }
}

void OXTAndroidInputControl::GetContentType(OXTExecContext& ctxt, OXTNativeControlInputContentType& r_type)
{
    jobject t_view;
    t_view = GetView();
    
    bool t_is_password;
    t_is_password = false;
    
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "getIsPassword", "b", &t_is_password);
    
    r_type = t_is_password ? kOXTNativeControlInputContentTypePassword : kOXTNativeControlInputContentTypePlain;
}

void OXTAndroidInputControl::GetScrollingEnabled(OXTExecContext& ctxt, bool& r_value)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "getScrollingEnabled", "b", &r_value);
}

void OXTAndroidInputControl::GetDataDetectorTypes(OXTExecContext& ctxt, OXTNativeControlInputDataDetectorType& r_type)
{
    jobject t_view;
    t_view = GetView();
    
    uint32_t t_type;
    t_type = 0;
    
    uint32_t t_detector_types;
    t_detector_types = 0;
    
    if (t_view != nil)
    {
        OXTAndroidObjectRemoteCall(t_view, "getDataDetectorTypes", "i", &t_type);
    
        if (t_type & kOXTInputDataTypeWebUrl)
            t_detector_types |= kOXTNativeControlInputDataDetectorTypeWebUrl;
        if (t_type & kOXTInputDataTypeMapAddress)
            t_detector_types |= kOXTNativeControlInputDataDetectorTypeMapAddress;
        if (t_type & kOXTInputDataTypePhoneNumber)
            t_type |= kOXTNativeControlInputDataDetectorTypePhoneNumber;
        if (t_detector_types & kOXTInputDataTypeEmailAddress)
            t_detector_types |= kOXTNativeControlInputDataDetectorTypeEmailAddress;
    }
    
    r_type = (OXTNativeControlInputDataDetectorType)t_detector_types;
}

void OXTAndroidInputControl::GetSelectedRange(OXTExecContext& ctxt, OXTNativeControlRange& r_range)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view != nil)
    {
        OXTAndroidObjectRemoteCall(t_view, "getSelectedRangeStart", "i", &r_range . start);
        OXTAndroidObjectRemoteCall(t_view, "getSelectedRangeLength", "i", &r_range . length);
    }
}

void OXTAndroidInputControl::ExecFocus(OXTExecContext& ctxt)
{
    jobject t_view;
    t_view = GetView();
    
    if (t_view == nil)
        return;
        
    OXTAndroidObjectRemoteCall(t_view, "focusControl", "v", nil);
}

////////////////////////////////////////////////////////////////////////////////

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_InputControl_doBeginEditing(JNIEnv *env, jobject object) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_InputControl_doBeginEditing(JNIEnv *env, jobject object)
{
    OXTAndroidControl *t_control = nil;
    
    if (OXTAndroidControl::FindByView(object, t_control))
        t_control->PostNotifyEvent(OXTM_input_begin_editing);
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_InputControl_doEndEditing(JNIEnv *env, jobject object) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_InputControl_doEndEditing(JNIEnv *env, jobject object)
{
    OXTAndroidControl *t_control = nil;
    
    if (OXTAndroidControl::FindByView(object, t_control))
        t_control->PostNotifyEvent(OXTM_input_end_editing);
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_InputControl_doTextChanged(JNIEnv *env, jobject object) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_InputControl_doTextChanged(JNIEnv *env, jobject object)
{
    OXTAndroidControl *t_control = nil;
    
    if (OXTAndroidControl::FindByView(object, t_control))
        t_control->PostNotifyEvent(OXTM_input_text_changed);
}

extern "C" JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_InputControl_doReturnKey(JNIEnv *env, jobject object) __attribute__((visibility("default")));
JNIEXPORT void JNICALL Java_com_runrev_android_nativecontrol_InputControl_doReturnKey(JNIEnv *env, jobject object)
{
    OXTAndroidControl *t_control = nil;
    
    if (OXTAndroidControl::FindByView(object, t_control))
        t_control->PostNotifyEvent(OXTM_input_return_key);
}

////////////////////////////////////////////////////////////////////////////////

jobject OXTAndroidInputControl::CreateView(void)
{
    jobject t_view = nil;
    OXTAndroidEngineRemoteCall("createInputControl", "o", &t_view);
    if (t_view != nil)
        OXTAndroidObjectRemoteCall(t_view, "setMultiLine", "vb", nil, m_is_multiline);
    return t_view;
}

void OXTAndroidInputControl::DeleteView(jobject p_view)
{
    JNIEnv *env;
    env = OXTJavaGetThreadEnv();
    
    env->DeleteGlobalRef(p_view);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTNativeInputControlCreate(OXTNativeControl *&r_control)
{
    OXTAndroidInputControl *t_control = new (nothrow) OXTAndroidInputControl();
    if (t_control == nil)
        return false;
    // configure as single-line input control
    t_control->SetMultiLine(false);
    
    r_control = t_control;
    return true;
}

bool OXTNativeMultiLineInputControlCreate(OXTNativeControl *&r_control)
{
    // configure as multi-line input control
    OXTAndroidInputControl *t_control = new (nothrow) OXTAndroidInputControl();
    if (t_control == nil)
        return false;
    t_control->SetMultiLine(true);
    
    r_control = t_control;
    return true;
}

////////////////////////////////////////////////////////////////////////////////
