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
#include <foundation-system.h>
#include <foundation-auto.h>
#include <foundation-chunk.h>

extern "C" OXT_DLLEXPORT_DEF void OXTByteEvalNumberOfBytesIn(OXTDataRef p_source, uindex_t& r_output)
{
    r_output = OXTDataGetLength(p_source);
}

extern "C" OXT_DLLEXPORT_DEF void OXTByteEvalIsAmongTheBytesOf(OXTDataRef p_needle, OXTDataRef p_target, bool p_is_not, bool& r_output)
{
    // Error if there is more than one byte.
    if (OXTDataGetLength(p_needle) != 1)
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("needle must be a single byte"), nil);
        return;
    }
    
    bool t_found = OXTDataContains(p_target, p_needle);
    
    if (p_is_not)
        t_found = !t_found;
    
    r_output = t_found;
}

extern "C" OXT_DLLEXPORT_DEF void OXTByteEvalContainsBytes(OXTDataRef p_target, OXTDataRef p_needle, bool& r_output)
{
    r_output = OXTDataContains(p_target, p_needle);
}
 
extern "C" OXT_DLLEXPORT_DEF void OXTByteEvalBeginsWithBytes(OXTDataRef p_target, OXTDataRef p_needle, bool& r_output)
{
    r_output = OXTDataBeginsWith(p_target, p_needle);
}

extern "C" OXT_DLLEXPORT_DEF void OXTByteEvalEndsWithBytes(OXTDataRef p_target, OXTDataRef p_needle, bool& r_output)
{
    r_output = OXTDataEndsWith(p_target, p_needle);
}

extern "C" OXT_DLLEXPORT_DEF void OXTByteEvalOffsetOfBytesInRange(OXTDataRef p_needle, OXTDataRef p_target, bool p_is_last, OXTRange p_range, uindex_t& r_output)
{
    // Incoming range must be 0-based.
    uindex_t t_offset;
    t_offset = 0;
    
    bool t_found;
    
    if (!OXTDataIsEmpty(p_needle))
    {
        if (!p_is_last)
            t_found = OXTDataFirstIndexOf(p_target, p_needle, p_range, t_offset);
        else
            t_found = OXTDataLastIndexOf(p_target, p_needle, p_range, t_offset);
        
        if (t_found)
            t_offset += p_range.offset + 1;
    }
    
    r_output = t_offset;
}

extern "C" OXT_DLLEXPORT_DEF void OXTByteEvalOffsetOfBytes(bool p_is_last, OXTDataRef p_needle, OXTDataRef p_target, uindex_t& r_output)
{
    return OXTByteEvalOffsetOfBytesInRange(p_needle, p_target, p_is_last, OXTRangeMake(0, UINDEX_MAX), r_output);
}

extern "C" OXT_DLLEXPORT_DEF void OXTByteEvalOffsetOfBytesAfter(bool p_is_last, OXTDataRef p_needle, index_t p_after, OXTDataRef p_target, uindex_t& r_output)
{
    uindex_t t_start, t_count;
    if (!OXTChunkGetExtentsOfByteChunkByExpressionInRange(p_target, nil, p_after, true, true, false, t_start, t_count))
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("chunk index out of range"), nil);
        return;
    }
    
    return OXTByteEvalOffsetOfBytesInRange(p_needle, p_target, p_is_last, OXTRangeMake(t_start + t_count, UINDEX_MAX), r_output);
}

extern "C" OXT_DLLEXPORT_DEF void OXTByteEvalOffsetOfBytesBefore(bool p_is_first, OXTDataRef p_needle, index_t p_before, OXTDataRef p_target, uindex_t& r_output)
{
    uindex_t t_start, t_count;
	if (0 == p_before)
	{
		t_start = UINDEX_MAX;
	}
	else if (!OXTChunkGetExtentsOfByteChunkByExpressionInRange(p_target, nil, p_before, true, false, true, t_start, t_count))
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("chunk index out of range"), nil);
        return;
    }
    
    return OXTByteEvalOffsetOfBytesInRange(p_needle, p_target, !p_is_first, OXTRangeMake(0, t_start), r_output);
}

extern "C" OXT_DLLEXPORT_DEF void OXTByteFetchByteRangeOf(index_t p_start, index_t p_finish, OXTDataRef p_target, OXTDataRef& r_output)
{
    uindex_t t_start, t_count;
    if (!OXTChunkGetExtentsOfByteChunkByRangeInRange(p_target, nil, p_start, p_finish, true, false, false, t_start, t_count))
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("chunk index out of range"), nil);
        return;
    }
    
    if (!OXTDataCopyRange(p_target, OXTRangeMake(t_start, t_count), r_output))
        return;
}

extern "C" OXT_DLLEXPORT_DEF void OXTByteStoreByteRangeOf(OXTDataRef p_value, index_t p_start, index_t p_finish, OXTDataRef& x_target)
{
    uindex_t t_start, t_count;
    if (!OXTChunkGetExtentsOfByteChunkByRangeInRange(x_target, nil, p_start, p_finish, true, false, false, t_start, t_count))
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("chunk index out of range"), nil);
        return;
    }
    
    OXTAutoDataRef t_data;
    if (!OXTDataMutableCopy(x_target, &t_data))
        return;
    
    if (!OXTDataReplace(*t_data, OXTRangeMake(t_start, t_count), p_value))
        return;
    
    OXTAutoDataRef t_new_data;
    if (!OXTDataCopy(*t_data, &t_new_data))
        return;
    
    OXTValueAssign(x_target, *t_new_data);
}

extern "C" OXT_DLLEXPORT_DEF void OXTByteFetchByteOf(index_t p_index, OXTDataRef p_target, OXTDataRef& r_output)
{
    OXTByteFetchByteRangeOf(p_index, p_index, p_target, r_output);
}

extern "C" OXT_DLLEXPORT_DEF void OXTByteStoreByteOf(OXTDataRef p_value, index_t p_index, OXTDataRef& x_target)
{
    OXTByteStoreByteRangeOf(p_value, p_index, p_index, x_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTByteFetchFirstByteOf(OXTDataRef p_target, OXTDataRef& r_output)
{
    OXTByteFetchByteOf(1, p_target, r_output);
}

extern "C" OXT_DLLEXPORT_DEF void OXTByteStoreFirstByteOf(OXTDataRef p_value, OXTDataRef& x_target)
{
    OXTByteStoreByteOf(p_value, 1, x_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTByteFetchLastByteOf(OXTDataRef p_target, OXTDataRef& r_output)
{
    OXTByteFetchByteOf(-1, p_target, r_output);
}

extern "C" OXT_DLLEXPORT_DEF void OXTByteStoreLastByteOf(OXTDataRef p_value, OXTDataRef& x_target)
{
    OXTByteStoreByteOf(p_value, -1, x_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTByteExecDeleteByteRangeOf(index_t p_start, index_t p_finish, OXTDataRef& x_target)
{
    OXTByteStoreByteRangeOf(kOXTEmptyData, p_start, p_finish, x_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTByteExecDeleteByteOf(index_t p_index, OXTDataRef& x_target)
{
    OXTByteStoreByteOf(kOXTEmptyData, p_index, x_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTByteExecDeleteFirstByteOf(OXTDataRef& x_target)
{
    OXTByteExecDeleteByteOf(1, x_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTByteExecDeleteLastByteOf(OXTDataRef& x_target)
{
    OXTByteExecDeleteByteOf(-1, x_target);
}

extern "C" OXT_DLLEXPORT_DEF bool OXTByteRepeatForEachByte(void*& x_iterator, OXTDataRef& r_iterand, OXTDataRef p_data)
{
    uintptr_t t_offset;
    t_offset = (uintptr_t)x_iterator;
    
    if (t_offset == OXTDataGetLength(p_data))
        return false;
    
    if (!OXTDataCopyRange(p_data, OXTRangeMake(t_offset, 1), r_iterand))
        return false;
    
    x_iterator = (void *)(t_offset + 1);
    
    return true;
}

////////////////////////////////////////////////////////////////////////////////

extern "C" OXT_DLLEXPORT_DEF void
OXTDataExecRandomBytes (uindex_t p_count, OXTDataRef & r_data)
{
	/* UNCHECKED */ OXTSRandomData (p_count, r_data);
}

////////////////////////////////////////////////////////////////////////////////

extern "C" OXT_DLLEXPORT_DEF void
OXTDataExecReverseBytesOf(OXTDataRef &x_data)
{
    OXTAutoDataRef t_data;
    if (!OXTDataMutableCopy(x_data, &t_data))
        return;
    if (!OXTDataReverse(*t_data))
        return;
    if (!t_data.MakeImmutable())
        return;
    OXTValueAssign(x_data, *t_data);
}

////////////////////////////////////////////////////////////////////////////////

extern "C" OXT_DLLEXPORT_DEF void
OXTByteEvalByteWithCode (uinteger_t p_value,
                        OXTDataRef & r_data)
{
	if (p_value > BYTE_MAX)
	{
		OXTErrorCreateAndThrow (kOXTGenericErrorTypeInfo,
		                       "reason", OXTSTR("overflow in byte operation"),
		                       nil);
		return;
	}

	const byte_t t_byte = p_value;

	OXTDataCreateWithBytes (&t_byte, 1, r_data);
}

extern "C" OXT_DLLEXPORT_DEF void
OXTByteEvalCodeOfByte (OXTDataRef p_data,
                      uinteger_t & r_value)
{
	if (1 != OXTDataGetLength (p_data))
	{
		OXTErrorThrowGeneric(OXTSTR("not a single byte"));
		return;
	}

	r_value = OXTDataGetByteAtIndex (p_data, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" bool com_livecode_byte_Initialize(void)
{
    return true;
}

extern "C" void com_livecode_byte_Finalize(void)
{
}

////////////////////////////////////////////////////////////////////////////////////////////////////
