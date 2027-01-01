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
#include <foundation-chunk.h>

extern "C" OXT_DLLEXPORT_DEF void OXTListEvalHeadOf(OXTProperListRef p_target, OXTValueRef& r_output)
{
	if (OXTProperListIsEmpty (p_target))
	{
		OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("chunk index out of range"), nil);
		return;
	}

    r_output = OXTValueRetain(OXTProperListFetchHead(p_target));
}

extern "C" OXT_DLLEXPORT_DEF void OXTListEvalTailOf(OXTProperListRef p_target, OXTValueRef& r_output)
{
	if (OXTProperListIsEmpty (p_target))
	{
		OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("chunk index out of range"), nil);
		return;
	}

    r_output = OXTValueRetain(OXTProperListFetchTail(p_target));
}

extern "C" OXT_DLLEXPORT_DEF void OXTListExecPushSingleElementOnto(OXTValueRef p_value, bool p_is_front, OXTProperListRef& x_target)
{
    OXTAutoProperListRef t_mutable_list;
    if (!OXTProperListMutableCopy(x_target, &t_mutable_list))
        return;
 
    OXTValueRef t_value;
    t_value = p_value != nil ? p_value : kOXTNull;
    
    if (p_is_front)
    {
        if (!OXTProperListPushElementOntoFront(*t_mutable_list, t_value))
            return;
    }
    else
    {
        if (!OXTProperListPushElementOntoBack(*t_mutable_list, t_value))
            return;
    }
    
    OXTAutoProperListRef t_immutable;
    if (!OXTProperListCopy(*t_mutable_list, &t_immutable))
        return;
    
    OXTValueAssign(x_target, *t_immutable);
}

extern "C" OXT_DLLEXPORT_DEF OXTValueRef OXTListExecPopElement(bool p_is_front, OXTProperListRef& x_source)
{
    OXTAutoProperListRef t_mutable_list;
    OXTAutoValueRef t_result;

    if (OXTProperListIsEmpty (x_source))
	{
		OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("pop from empty list"), nil);
		return nil;
	}

    if (!OXTProperListMutableCopy(x_source, &t_mutable_list))
        return NULL;
    
    if (p_is_front)
    {
	    if (!OXTProperListPopFront(*t_mutable_list, &t_result))
            return NULL;
    }
    else
    {
        if (!OXTProperListPopBack(*t_mutable_list, &t_result))
            return NULL;
    }
    
    OXTAutoProperListRef t_immutable;
    if (!OXTProperListCopy(*t_mutable_list, &t_immutable))
        return NULL;
    
    OXTValueAssign(x_source, *t_immutable);

    return t_result.Take();
}

extern "C" OXT_DLLEXPORT_DEF void OXTListEvalNumberOfElementsIn(OXTProperListRef p_target, uindex_t& r_output)
{
    r_output = OXTProperListGetLength(p_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListEvalIsAmongTheElementsOf(OXTValueRef p_needle, OXTProperListRef p_target, bool& r_output)
{
    OXTValueRef t_value;
    t_value = p_needle != nil ? p_needle : kOXTNull;
    
    uindex_t t_dummy;
    r_output = OXTProperListFirstIndexOfElement(p_target, t_value, 0, t_dummy);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListEvalContainsElements(OXTProperListRef p_target, OXTProperListRef p_needle, bool& r_output)
{
    uindex_t t_dummy;
    r_output = OXTProperListFirstOffsetOfList(p_target, p_needle, 0, t_dummy);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListFetchElementOf(index_t p_index, OXTProperListRef p_target, OXTValueRef& r_output)
{
    uindex_t t_start, t_count;
    if (!OXTChunkGetExtentsOfElementChunkByExpressionInRange(p_target, nil, p_index, true, false, false, t_start, t_count))
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("chunk index out of range"), nil);
        return;
    }
    
    r_output = OXTValueRetain(OXTProperListFetchElementAtIndex(p_target, t_start));
}

extern "C" OXT_DLLEXPORT_DEF void OXTListStoreElementOf(OXTValueRef p_value, index_t p_index, OXTProperListRef& x_target)
{
    uindex_t t_start, t_count;
    if (!OXTChunkGetExtentsOfElementChunkByExpressionInRange(x_target, nil, p_index, true, false, false, t_start, t_count))
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("chunk index out of range"), nil);
        return;
    }
    
    OXTAutoProperListRef t_mutable_list;
    if (!OXTProperListMutableCopy(x_target, &t_mutable_list))
        return;
    
    OXTValueRef t_value;
    t_value = p_value != nil ? p_value : kOXTNull;
    
    OXTProperListRemoveElements(*t_mutable_list, t_start, t_count);
    OXTProperListInsertElement(*t_mutable_list, t_value, t_start);
    
    OXTAutoProperListRef t_immutable;
    if (!OXTProperListCopy(*t_mutable_list, &t_immutable))
        return;
    
    OXTValueAssign(x_target, *t_immutable);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListFetchElementRangeOf(index_t p_start, index_t p_finish, OXTProperListRef p_target, OXTProperListRef& r_output)
{
    uindex_t t_start, t_count;
    if (!OXTChunkGetExtentsOfElementChunkByRangeInRange(p_target, nil, p_start, p_finish, true, false, false, t_start, t_count))
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("chunk index out of range"), nil);
        return;
    }
    
    OXTProperListCopySublist(p_target, OXTRangeMake(t_start, t_count), r_output);
}

// The elements that something is put into. When the last one is before the first, there are
// none, and it is put before the first; but that one, too, has to be in the list or right
// after it.
static bool OXTListGetElementsToReplace(OXTProperListRef p_target, index_t p_start, index_t p_finish, uindex_t& r_start, uindex_t& r_count)
{
    return OXTChunkGetExtentsOfElementChunkByRangeInRange(p_target, nil, p_start, p_finish, true, false, false, r_start, r_count) &&
        r_start <= OXTProperListGetLength(p_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListStoreElementRangeOf(OXTValueRef p_value, index_t p_start, index_t p_finish, OXTProperListRef& x_target)
{
    uindex_t t_start, t_count;
    if (!OXTListGetElementsToReplace(x_target, p_start, p_finish, t_start, t_count))
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("chunk index out of range"), nil);
        return;
    }
    
    OXTAutoProperListRef t_mutable_list;
    if (!OXTProperListMutableCopy(x_target, &t_mutable_list))
        return;
    
    OXTValueRef t_value;
    t_value = p_value != nil ? p_value : kOXTNull;
    
    OXTProperListRemoveElements(*t_mutable_list, t_start, t_count);
    OXTProperListInsertElement(*t_mutable_list, t_value, t_start);
    
    OXTAutoProperListRef t_immutable;
    if (!OXTProperListCopy(*t_mutable_list, &t_immutable))
        return;
    
    OXTValueAssign(x_target, *t_immutable);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListFetchIndexOf(OXTProperListRef p_target, index_t p_index, OXTValueRef& r_output)
{
    OXTListFetchElementOf(p_index, p_target, r_output);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListStoreIndexOf(OXTValueRef p_value, OXTProperListRef& x_target, index_t p_index)
{
    OXTValueRef t_value;
    t_value = p_value != nil ? p_value : kOXTNull;
    OXTListStoreElementOf(t_value, p_index, x_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListStoreAfterElementOf(OXTValueRef p_value, index_t p_index, OXTProperListRef& x_target)
{
    uindex_t t_start, t_count;
    if (!OXTChunkGetExtentsOfElementChunkByExpressionInRange(x_target, nil, p_index, true, true, false, t_start, t_count))
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("chunk index out of range"), nil);
        return;
    }
    
    t_start += t_count;
    
    OXTAutoProperListRef t_mutable_list;
    if (!OXTProperListMutableCopy(x_target, &t_mutable_list))
        return;
    
    OXTValueRef t_value;
    t_value = p_value != nil ? p_value : kOXTNull;
    
    OXTProperListInsertElement(*t_mutable_list, t_value, t_start);
    
    OXTAutoProperListRef t_immutable;
    if (!OXTProperListCopy(*t_mutable_list, &t_immutable))
        return;
    
    OXTValueAssign(x_target, *t_immutable);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListStoreBeforeElementOf(OXTValueRef p_value, index_t p_index, OXTProperListRef& x_target)
{
    uindex_t t_start, t_count;
    if (!OXTChunkGetExtentsOfElementChunkByExpressionInRange(x_target, nil, p_index, true, false, true, t_start, t_count))
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("chunk index out of range"), nil);
        return;
    }
    
    OXTAutoProperListRef t_mutable_list;
    if (!OXTProperListMutableCopy(x_target, &t_mutable_list))
        return;
    
    OXTValueRef t_value;
    t_value = p_value != nil ? p_value : kOXTNull;
    
    OXTProperListInsertElement(*t_mutable_list, t_value, t_start);
    
    OXTAutoProperListRef t_immutable;
    if (!OXTProperListCopy(*t_mutable_list, &t_immutable))
        return;
    
    OXTValueAssign(x_target, *t_immutable);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListFetchFirstElementOf(OXTProperListRef p_target, OXTValueRef& r_output)
{
    OXTListFetchElementOf(1, p_target, r_output);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListStoreFirstElementOf(OXTValueRef p_value, OXTProperListRef& x_target)
{
    OXTValueRef t_value;
    t_value = p_value != nil ? p_value : kOXTNull;
    OXTListStoreElementOf(t_value, 1, x_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListFetchLastElementOf(OXTProperListRef p_target, OXTValueRef& r_output)
{
    OXTListFetchElementOf(-1, p_target, r_output);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListStoreLastElementOf(OXTValueRef p_value, OXTProperListRef& x_target)
{
    OXTValueRef t_value;
    t_value = p_value != nil ? p_value : kOXTNull;
    OXTListStoreElementOf(t_value, -1, x_target);
}

////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" OXT_DLLEXPORT_DEF void OXTListSpliceIntoElementRangeOf(OXTProperListRef p_list, index_t p_start, index_t p_finish, OXTProperListRef& x_target)
{
    uindex_t t_start, t_count;
    if (!OXTListGetElementsToReplace(x_target, p_start, p_finish, t_start, t_count))
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("chunk index out of range"), nil);
        return;
    }
    
    OXTAutoProperListRef t_mutable_list;
    if (!OXTProperListMutableCopy(x_target, &t_mutable_list))
        return;
    
    OXTProperListRemoveElements(*t_mutable_list, t_start, t_count);
    OXTProperListInsertList(*t_mutable_list, p_list, t_start);
    
    OXTAutoProperListRef t_immutable;
    if (!OXTProperListCopy(*t_mutable_list, &t_immutable))
        return;
    
    OXTValueAssign(x_target, *t_immutable);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListSpliceIntoElementOf(OXTProperListRef p_list, index_t p_index, OXTProperListRef& x_target)
{
    OXTListSpliceIntoElementRangeOf(p_list, p_index, p_index, x_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListSpliceBeforeElementOf(OXTProperListRef p_list, index_t p_index, OXTProperListRef& x_target)
{
    uindex_t t_start, t_count;
    if (!OXTChunkGetExtentsOfElementChunkByExpressionInRange(x_target, nil, p_index, true, false, true, t_start, t_count))
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("chunk index out of range"), nil);
        return;
    }
    
    OXTAutoProperListRef t_mutable_list;
    if (!OXTProperListMutableCopy(x_target, &t_mutable_list))
        return;

    OXTProperListInsertList(*t_mutable_list, p_list, t_start);
    
    OXTAutoProperListRef t_immutable;
    if (!OXTProperListCopy(*t_mutable_list, &t_immutable))
        return;
    
    OXTValueAssign(x_target, *t_immutable);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListSpliceAfterElementOf(OXTProperListRef p_list, index_t p_index, OXTProperListRef& x_target)
{
    uindex_t t_start, t_count;
    if (!OXTChunkGetExtentsOfElementChunkByExpressionInRange(x_target, nil, p_index, true, true, false, t_start, t_count))
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("chunk index out of range"), nil);
        return;
    }
    
    t_start += t_count;
    
    OXTAutoProperListRef t_mutable_list;
    if (!OXTProperListMutableCopy(x_target, &t_mutable_list))
        return;
    
    OXTProperListInsertList(*t_mutable_list, p_list, t_start);
    
    OXTAutoProperListRef t_immutable;
    if (!OXTProperListCopy(*t_mutable_list, &t_immutable))
        return;
    
    OXTValueAssign(x_target, *t_immutable);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListSpliceBefore(OXTProperListRef p_list, OXTProperListRef& x_target)
{
    OXTListSpliceBeforeElementOf(p_list, 1, x_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListSpliceAfter(OXTProperListRef p_list, OXTProperListRef& x_target)
{
    OXTListSpliceAfterElementOf(p_list, -1, x_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListSpliceIntoFirstElementOf(OXTProperListRef p_list, OXTProperListRef& x_target)
{
    OXTListSpliceIntoElementOf(p_list, 1, x_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListSpliceIntoLastElementOf(OXTProperListRef p_list, OXTProperListRef& x_target)
{
    OXTListSpliceIntoElementOf(p_list, -1, x_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListExecDeleteElementRangeOf(index_t p_start, index_t p_finish, OXTProperListRef& x_target)
{
    OXTListSpliceIntoElementRangeOf(kOXTEmptyProperList, p_start, p_finish, x_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListExecDeleteElementOf(index_t p_index, OXTProperListRef& x_target)
{
    OXTListSpliceIntoElementOf(kOXTEmptyProperList, p_index, x_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListExecDeleteFirstElementOf(OXTProperListRef& x_target)
{
    OXTListExecDeleteElementOf(1, x_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListExecDeleteLastElementOf(OXTProperListRef& x_target)
{
    OXTListExecDeleteElementOf(-1, x_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListEvalEmpty(OXTProperListRef& r_output)
{
    r_output = OXTValueRetain(kOXTEmptyProperList);
}

extern "C" OXT_DLLEXPORT_DEF bool OXTListRepeatForEachElement(void*& x_iterator, OXTValueRef& r_iterand, OXTProperListRef p_list)
{
    uintptr_t t_offset;
    t_offset = (uintptr_t)x_iterator;
    
    if (t_offset == OXTProperListGetLength(p_list))
        return false;
    
    r_iterand = OXTValueRetain(OXTProperListFetchElementAtIndex(p_list, t_offset));
    
    x_iterator = (void *)(t_offset + 1);
    
    return true;
}

extern "C" OXT_DLLEXPORT_DEF void OXTListEvalBeginsWith(OXTProperListRef p_list, OXTProperListRef p_prefix, bool& r_output)
{
    r_output = OXTProperListBeginsWithList(p_list, p_prefix);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListEvalEndsWith(OXTProperListRef p_list, OXTProperListRef p_suffix, bool& r_output)
{
    r_output = OXTProperListEndsWithList(p_list, p_suffix);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListEvalIsEqualTo(OXTProperListRef p_left, OXTProperListRef p_right, bool& r_output)
{
    r_output = OXTProperListIsEqualTo(p_left, p_right);
}

extern "C" OXT_DLLEXPORT_DEF void OXTListEvalIsNotEqualTo(OXTProperListRef p_left, OXTProperListRef p_right, bool& r_output)
{
    r_output = !OXTProperListIsEqualTo(p_left, p_right);
}

////////////////////////////////////////////////////////////////

static void
OXTListEvalIndexOfElementInRange (bool p_is_last,
                                 OXTValueRef p_needle,
                                 OXTProperListRef p_haystack,
                                 OXTRange p_range,
                                 uindex_t & r_output)
{
	if (OXTProperListIsEmpty (p_haystack))
	{
		r_output = 0;
		return;
	}

	uindex_t t_offset = 0;
	bool t_found = false;
	if (!p_is_last)
		t_found = OXTProperListFirstIndexOfElementInRange (p_haystack, p_needle,
		                                                  p_range, t_offset);
	else
		t_found = OXTProperListLastIndexOfElementInRange (p_haystack, p_needle,
		                                                 p_range, t_offset);

	if (t_found)
		r_output = t_offset + p_range.offset + 1;
	else
		r_output = 0;
}

extern "C" OXT_DLLEXPORT_DEF void
OXTListEvalIndexOfElement (bool p_is_last,
                          OXTValueRef p_needle,
                          OXTProperListRef p_haystack,
                          uindex_t & r_output)
{
	OXTRange t_range = OXTRangeMake (0, UINDEX_MAX);
	OXTListEvalIndexOfElementInRange (p_is_last, p_needle, p_haystack, t_range, r_output);
}

extern "C" OXT_DLLEXPORT_DEF void
OXTListEvalIndexOfElementAfter (bool p_is_last,
                               OXTValueRef p_needle,
                               index_t p_after,
                               OXTProperListRef p_haystack,
                               uindex_t & r_output)
{
	uindex_t t_start, t_count;
	if (!OXTChunkGetExtentsOfElementChunkByExpressionInRange (p_haystack, nil,
	        p_after, true, true, false, t_start, t_count) &&
	    p_after != 0)
	{
		OXTErrorCreateAndThrow (kOXTGenericErrorTypeInfo, "reason",
		                       OXTSTR("chunk index out of range"), nil);
		return;
	}

	OXTListEvalIndexOfElementInRange (p_is_last, p_needle, p_haystack,
	                                 OXTRangeMake(t_start + t_count, UINDEX_MAX),
	                                 r_output);
}

extern "C" OXT_DLLEXPORT_DEF void
OXTListEvalIndexOfElementBefore (bool p_is_first,
                               OXTValueRef p_needle,
                               index_t p_before,
                               OXTProperListRef p_haystack,
                               uindex_t & r_output)
{
	uindex_t t_start, t_count;
	if (p_before == 0)
	{
		t_start = UINDEX_MAX;
	} else if (!OXTChunkGetExtentsOfElementChunkByExpressionInRange (p_haystack,
	                nil, p_before, true, false, true, t_start, t_count))
	{
		OXTErrorCreateAndThrow (kOXTGenericErrorTypeInfo, "reason",
		                       OXTSTR("chunk index out of range"), nil);
		return;
	}

	OXTListEvalIndexOfElementInRange (!p_is_first, p_needle, p_haystack,
	                                 OXTRangeMake(0, t_start),
	                                 r_output);
}

////////////////////////////////////////////////////////////////

static void
OXTListEvalOffsetOfListInRange (bool p_is_last,
                               OXTProperListRef p_needle,
                               OXTProperListRef p_haystack,
                               OXTRange p_range,
                               uindex_t & r_output)
{
	if (OXTProperListIsEmpty (p_haystack))
	{
		r_output = 0;
		return;
	}

	uindex_t t_offset = 0;
	bool t_found = false;
	if (!p_is_last)
		t_found = OXTProperListFirstOffsetOfListInRange (p_haystack, p_needle,
		                                                p_range, t_offset);
	else
		t_found = OXTProperListLastOffsetOfListInRange (p_haystack, p_needle,
		                                               p_range, t_offset);

	if (t_found)
		r_output = t_offset + p_range.offset + 1;
	else
		r_output = 0;
}

extern "C" OXT_DLLEXPORT_DEF void
OXTListEvalOffsetOfList (bool p_is_last,
                        OXTProperListRef p_needle,
                        OXTProperListRef p_haystack,
                        uindex_t & r_output)
{
	OXTRange t_range = OXTRangeMake (0, UINDEX_MAX);
	OXTListEvalOffsetOfListInRange (p_is_last, p_needle, p_haystack, t_range, r_output);
}

extern "C" OXT_DLLEXPORT_DEF void
OXTListEvalOffsetOfListAfter (bool p_is_last,
                             OXTProperListRef p_needle,
                             index_t p_after,
                             OXTProperListRef p_haystack,
                             uindex_t & r_output)
{
	uindex_t t_start, t_count;
	if (!OXTChunkGetExtentsOfElementChunkByExpressionInRange (p_haystack, nil,
	        p_after, true, true, false, t_start, t_count) &&
	    p_after != 0)
	{
		OXTErrorCreateAndThrow (kOXTGenericErrorTypeInfo, "reason",
		                       OXTSTR("chunk index out of range"), nil);
		return;
	}

	OXTListEvalOffsetOfListInRange (p_is_last, p_needle, p_haystack,
	                               OXTRangeMake(t_start + t_count, UINDEX_MAX),
	                               r_output);
}

extern "C" OXT_DLLEXPORT_DEF void
OXTListEvalOffsetOfListBefore (bool p_is_first,
                              OXTProperListRef p_needle,
                              index_t p_before,
                              OXTProperListRef p_haystack,
                              uindex_t & r_output)
{
	uindex_t t_start, t_count;
	if (p_before == 0)
	{
		t_start = UINDEX_MAX;
	} else if (!OXTChunkGetExtentsOfElementChunkByExpressionInRange (p_haystack,
	                nil, p_before, true, false, true, t_start, t_count))
	{
		OXTErrorCreateAndThrow (kOXTGenericErrorTypeInfo, "reason",
		                       OXTSTR("chunk index out of range"), nil);
		return;
	}

	OXTListEvalOffsetOfListInRange (!p_is_first, p_needle, p_haystack,
	                               OXTRangeMake(0, t_start),
	                               r_output);
}

////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" OXT_DLLEXPORT_DEF void
OXTListEvalConcatenate(OXTProperListRef p_left,
                      OXTProperListRef p_right,
                      OXTProperListRef & r_result)
{
	OXTAutoProperListRef t_result;
	if (!OXTProperListMutableCopy(p_left, &t_result))
		return;
	if (!OXTProperListAppendList(*t_result, p_right))
		return;
	r_result = t_result.Take();
}

////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" OXT_DLLEXPORT_DEF void
OXTListExecReverseElementsOf(OXTProperListRef& x_list)
{
    OXTAutoProperListRef t_list;
    if (!OXTProperListMutableCopy(x_list, &t_list))
        return;
    if (!OXTProperListReverse(*t_list))
        return;
    if (!t_list.MakeImmutable())
        return;
    OXTValueAssign(x_list, *t_list);
}

////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" bool com_livecode_list_Initialize(void)
{
    return true;
}

extern "C" void com_livecode_list_Finalize(void)
{
}

////////////////////////////////////////////////////////////////////////////////////////////////////
