/* Modified from LiveCode Community. This copy, OpenXTalk-Beyond's
   (https://github.com/SethMorrowSoftware/OpenXTalk-Beyond), has changes by
   Seth Morrow (2026); its Git history and CHANGELOG.md say what changed. */

#include <foundation.h>
#include <foundation-auto.h>

static bool OXTTypeValueIsEmpty(OXTValueRef p_value)
{
    return p_value != kOXTNull &&
    (p_value == kOXTEmptyName ||
    (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeArray && OXTArrayIsEmpty((OXTArrayRef)p_value)) ||
    (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeString && OXTStringIsEmpty((OXTStringRef)p_value)) ||
    (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeName && OXTNameIsEmpty((OXTNameRef)p_value)) ||
    (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeData && OXTDataIsEmpty((OXTDataRef)p_value)) ||
    (OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeProperList && OXTProperListIsEmpty((OXTProperListRef)p_value)));
}

extern "C" OXT_DLLEXPORT_DEF void OXTTypeEvalIsEmpty(OXTValueRef p_target, bool& r_output)
{
    r_output = OXTTypeValueIsEmpty(p_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTTypeEvalIsNotEmpty(OXTValueRef p_target, bool& r_output)
{
    bool t_empty;
    OXTTypeEvalIsEmpty(p_target, t_empty);
    
    r_output = !t_empty;
}

extern "C" OXT_DLLEXPORT_DEF void OXTTypeEvalIsDefined(OXTValueRef *p_target, bool& r_output)
{
    r_output = (p_target != nil && *p_target != kOXTNull);
}

extern "C" OXT_DLLEXPORT_DEF void OXTTypeEvalIsNotDefined(OXTValueRef *p_target, bool& r_output)
{
    bool t_defined;
    OXTTypeEvalIsDefined(p_target, t_defined);
    
    r_output = !t_defined;
}

extern "C" OXT_DLLEXPORT_DEF void OXTTypeEvalIsABoolean(OXTValueRef p_value, bool& r_output)
{
    if (p_value != nil)
        r_output = OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeBoolean;
    else
        r_output = false;
}

extern "C" OXT_DLLEXPORT_DEF void OXTTypeEvalIsANumber(OXTValueRef p_value, bool& r_output)
{
    if (p_value != nil)
        r_output = OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeNumber;
    else
        r_output = false;
}

extern "C" OXT_DLLEXPORT_DEF void OXTTypeEvalIsAString(OXTValueRef p_value, bool& r_output)
{
    if (p_value != nil)
        r_output = OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeString;
    else
        r_output = false;
}

extern "C" OXT_DLLEXPORT_DEF void OXTTypeEvalIsAData(OXTValueRef p_value, bool& r_output)
{
    if (p_value != nil)
        r_output = OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeData;
    else
        r_output = false;
}

extern "C" OXT_DLLEXPORT_DEF void OXTTypeEvalIsAnArray(OXTValueRef p_value, bool& r_output)
{
    if (p_value != nil)
        r_output = OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeArray;
    else
        r_output = false;
}

extern "C" OXT_DLLEXPORT_DEF void OXTTypeEvalIsAList(OXTValueRef p_value, bool& r_output)
{
    if (p_value != nil)
        r_output = OXTValueGetTypeCode(p_value) == kOXTValueTypeCodeProperList;
    else
        r_output = false;
}

extern "C" OXT_DLLEXPORT_DEF void OXTNothingEvalIsNothingEqualTo(OXTNullRef p_left, OXTValueRef p_right, bool& r_output)
{
    r_output = p_right == nil;
}

extern "C" OXT_DLLEXPORT_DEF void OXTNothingEvalIsEqualToNothing(OXTValueRef p_left, OXTNullRef p_right, bool& r_output)
{
    r_output = p_left == nil;
}

extern "C" OXT_DLLEXPORT_DEF void OXTNothingEvalIsNothingNotEqualTo(OXTNullRef p_left, OXTValueRef p_right, bool& r_output)
{
    r_output = p_right != nil;
}

extern "C" OXT_DLLEXPORT_DEF void OXTNothingEvalIsNotEqualToNothing(OXTValueRef p_left, OXTNullRef p_right, bool& r_output)
{
    r_output = p_left != nil;
}

extern "C" OXT_DLLEXPORT_DEF void OXTNothingEvalIsNothingEqualToNothing(OXTValueRef, OXTValueRef, bool& r_output)
{
    r_output = true;
}

extern "C" OXT_DLLEXPORT_DEF void OXTNothingEvalIsNothingNotEqualToNothing(OXTValueRef, OXTValueRef, bool& r_output)
{
    r_output = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" bool com_livecode_type_Initialize (void)
{
	return true;
}

extern "C" void com_livecode_type_Finalize (void)
{
	;
}

////////////////////////////////////////////////////////////////
