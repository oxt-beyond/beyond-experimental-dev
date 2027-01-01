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

#include <foundation.h>
#include <foundation-auto.h>

static compare_t OXTSortCompareText(void *context, OXTValueRef p_left, OXTValueRef p_right)
{
    // Since there are no default type conversions, sort all strings before anything else.
    OXTStringOptions t_options = *(OXTStringOptions *)context;
    
    return OXTStringCompareTo((OXTStringRef)p_left, (OXTStringRef)p_right, t_options);
}

static compare_t OXTSortCompareBinary(void *context, OXTValueRef p_left, OXTValueRef p_right)
{
    return OXTDataCompareTo((OXTDataRef)p_left, (OXTDataRef)p_right);
}

static compare_t OXTSortCompareNumeric(void *context, OXTValueRef p_left, OXTValueRef p_right)
{
    return (OXTNumberFetchAsReal((OXTNumberRef)p_left) < OXTNumberFetchAsReal((OXTNumberRef)p_right)) ? -1 : 1;
}

static compare_t OXTSortCompareDateTime(void *context, OXTValueRef p_left, OXTValueRef p_right)
{
    // Date time objects not yet implemented
    return 0;
}

extern "C" OXT_DLLEXPORT_DEF void OXTSortExecSortList(OXTProperListRef& x_target, bool p_descending)
{
    OXTValueTypeCode t_type;
    if (!OXTProperListIsHomogeneous(x_target, t_type))
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("list elements are not all of the same type"), nil);
        return;
    }
    
    OXTAutoProperListRef t_mutable_list;
    if (!OXTProperListMutableCopy(x_target, &t_mutable_list))
        return;
    
    switch (t_type)
    {
        case kOXTValueTypeCodeString:
            // AL-2015-02-13: [[ Bug 14599 ]] Use exact comparison here for consistency.
            OXTStringOptions t_option;
            t_option = kOXTStringOptionCompareExact;
            OXTProperListStableSort(*t_mutable_list, p_descending, OXTSortCompareText, &t_option);
            break;
        case kOXTValueTypeCodeData:
            OXTProperListStableSort(*t_mutable_list, p_descending, OXTSortCompareBinary, nil);
            break;
        case kOXTValueTypeCodeNumber:
            OXTProperListStableSort(*t_mutable_list, p_descending, OXTSortCompareNumeric, nil);
            break;
        default:
            OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("list type does not have default comparison operator"), nil);
            return;
    }
    
    OXTAutoProperListRef t_sorted_list;
    if (!OXTProperListCopy(*t_mutable_list, &t_sorted_list))
        return;
    
    OXTValueAssign(x_target, *t_sorted_list);
}

extern "C" OXT_DLLEXPORT_DEF void OXTSortExecSortListAscending(OXTProperListRef& x_target)
{
    OXTSortExecSortList(x_target, false);
}

extern "C" OXT_DLLEXPORT_DEF void OXTSortExecSortListDescending(OXTProperListRef& x_target)
{
    OXTSortExecSortList(x_target, true);
}

extern "C" OXT_DLLEXPORT_DEF void OXTSortExecSortListText(OXTProperListRef& x_target, bool p_descending)
{
    if (!OXTProperListIsListOfType(x_target, kOXTValueTypeCodeString))
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("list contains non-string element"), nil);
        return;
    }
    
    OXTAutoProperListRef t_mutable_list;
    if (!OXTProperListMutableCopy(x_target, &t_mutable_list))
        return;
    
    // AL-2015-02-13: [[ Bug 14599 ]] Use exact comparison here for consistency.
    OXTStringOptions t_option;
    t_option = kOXTStringOptionCompareExact;
    OXTProperListStableSort(*t_mutable_list, p_descending, OXTSortCompareText, &t_option);
    
    OXTAutoProperListRef t_sorted_list;
    if (!OXTProperListCopy(*t_mutable_list, &t_sorted_list))
        return;
    
    OXTValueAssign(x_target, *t_sorted_list);
}

extern "C" OXT_DLLEXPORT_DEF void OXTSortExecSortListAscendingText(OXTProperListRef& x_target)
{
    OXTSortExecSortListText(x_target, false);
}

extern "C" OXT_DLLEXPORT_DEF void OXTSortExecSortListDescendingText(OXTProperListRef& x_target)
{
    OXTSortExecSortListText(x_target, true);
}

extern "C" OXT_DLLEXPORT_DEF void OXTSortExecSortListBinary(OXTProperListRef& x_target, bool p_descending)
{
    if (!OXTProperListIsListOfType(x_target, kOXTValueTypeCodeData))
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("list contains non-data element"), nil);
        return;
    }
    
    OXTAutoProperListRef t_mutable_list;
    if (!OXTProperListMutableCopy(x_target, &t_mutable_list))
        return;
    
    OXTProperListStableSort(*t_mutable_list, p_descending, OXTSortCompareBinary, nil);
    
    OXTAutoProperListRef t_sorted_list;
    if (!OXTProperListCopy(*t_mutable_list, &t_sorted_list))
        return;
    
    OXTValueAssign(x_target, *t_sorted_list);
}

extern "C" OXT_DLLEXPORT_DEF void OXTSortExecSortListAscendingBinary(OXTProperListRef& x_target)
{
    OXTSortExecSortListBinary(x_target, false);
}

extern "C" OXT_DLLEXPORT_DEF void OXTSortExecSortListDescendingBinary(OXTProperListRef& x_target)
{
    OXTSortExecSortListBinary(x_target, true);
}

extern "C" OXT_DLLEXPORT_DEF void OXTSortExecSortListNumeric(OXTProperListRef& x_target, bool p_descending)
{
    if (!OXTProperListIsListOfType(x_target, kOXTValueTypeCodeNumber))
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("list contains non-numeric element"), nil);
        return;
    }
    
    OXTAutoProperListRef t_mutable_list;
    if (!OXTProperListMutableCopy(x_target, &t_mutable_list))
        return;
    
    OXTProperListStableSort(*t_mutable_list, p_descending, OXTSortCompareNumeric, nil);
    
    OXTAutoProperListRef t_sorted_list;
    if (!OXTProperListCopy(*t_mutable_list, &t_sorted_list))
        return;
    
    OXTValueAssign(x_target, *t_sorted_list);
}

extern "C" OXT_DLLEXPORT_DEF void OXTSortExecSortListAscendingNumeric(OXTProperListRef& x_target)
{
    OXTSortExecSortListNumeric(x_target, false);
}

extern "C" OXT_DLLEXPORT_DEF void OXTSortExecSortListDescendingNumeric(OXTProperListRef& x_target)
{
    OXTSortExecSortListNumeric(x_target, true);
}

static void OXTSortExecSortListDateTime(OXTProperListRef& x_target, bool p_descending)
{
    OXTAutoProperListRef t_mutable_list;
    if (!OXTProperListMutableCopy(x_target, &t_mutable_list))
        return;
    
    OXTProperListStableSort(*t_mutable_list, false, OXTSortCompareDateTime, nil);
    
    OXTAutoProperListRef t_sorted_list;
    if (!OXTProperListCopy(*t_mutable_list, &t_sorted_list))
        return;
    
    OXTValueAssign(x_target, *t_sorted_list);
}

extern "C" OXT_DLLEXPORT_DEF void OXTSortExecSortListAscendingDateTime(OXTProperListRef& x_target)
{
    OXTSortExecSortListDateTime(x_target, false);
}

extern "C" OXT_DLLEXPORT_DEF void OXTSortExecSortListDescendingDateTime(OXTProperListRef& x_target)
{
   OXTSortExecSortListDateTime(x_target, true);
}

////////////////////////////////////////////////////////////////

static compare_t OXTSortCompareUsingHandler(void *context, OXTValueRef p_left, OXTValueRef p_right)
{
    OXTHandlerRef t_handler;
    t_handler = *(OXTHandlerRef *)context;
    
    OXTAutoValueRefArray t_values;
    t_values.Push(p_left);
    t_values.Push(p_right);
    
    OXTAutoValueRef t_result;
    OXTHandlerInvoke(t_handler, t_values . Ptr(), t_values . Size(), &t_result);
    
    if (*t_result != nil && OXTValueGetTypeCode(*t_result) == kOXTValueTypeCodeNumber)
        return OXTNumberFetchAsInteger((OXTNumberRef)*t_result);
    
    return 0;
}

extern "C" OXT_DLLEXPORT_DEF void OXTSortExecSortListUsingHandler(OXTProperListRef& x_target, OXTHandlerRef p_handler)
{
    OXTAutoProperListRef t_mutable_list;
    if (!OXTProperListMutableCopy(x_target, &t_mutable_list))
        return;
    
    OXTProperListStableSort(*t_mutable_list, false, OXTSortCompareUsingHandler, &p_handler);
    
    OXTAutoProperListRef t_sorted_list;
    if (!OXTProperListCopy(*t_mutable_list, &t_sorted_list))
        return;
    
    OXTValueAssign(x_target, *t_sorted_list);
}

////////////////////////////////////////////////////////////////

extern "C" bool com_livecode_sort_Initialize (void)
{
	return true;
}

extern "C" void com_livecode_sort_Finalize (void)
{
}

////////////////////////////////////////////////////////////////////////////////////////////////////
