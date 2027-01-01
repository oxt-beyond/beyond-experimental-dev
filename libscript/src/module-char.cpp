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

bool OXTCharEvaluateChunk(OXTStringRef p_target, OXTRange p_grapheme_range, OXTStringRef& r_output)
{
    OXTRange t_range;
    OXTStringMapGraphemeIndices(p_target, p_grapheme_range, t_range);
    
    return OXTStringCopySubstring(p_target, t_range, r_output);
}

bool OXTCharStoreChunk(OXTStringRef &x_target, OXTStringRef p_value, OXTRange p_grapheme_range, OXTStringRef& r_output)
{
    OXTAutoStringRef t_string;
    if (!OXTStringMutableCopy(x_target, &t_string))
        return false;
    
    OXTRange t_range;
    OXTStringMapGraphemeIndices(x_target, p_grapheme_range, t_range);
    
    if (!OXTStringReplace(*t_string, OXTRangeMake(t_range . offset, t_range . length), p_value))
        return false;
    
    OXTAutoStringRef t_new_string;
    if (!OXTStringCopy(*t_string, &t_new_string))
        return false;
    
    OXTValueAssign(x_target, *t_new_string);
    return true;
}

extern "C" OXT_DLLEXPORT_DEF void OXTCharEvalNumberOfCharsIn(OXTStringRef p_target, index_t& r_output)
{
    OXTAutoPointer<OXTTextChunkIterator> tci =
            OXTChunkCreateTextChunkIterator(p_target, nil, kOXTChunkTypeCharacter, nil, nil, kOXTStringOptionCompareExact);
    if (!tci)
        return;
    r_output = tci -> CountChunks();
}

extern "C" OXT_DLLEXPORT_DEF void OXTCharEvalIsAmongTheCharsOf(OXTStringRef p_needle, OXTStringRef p_target, bool& r_output)
{
    // Error if there is more than one char in needle.
    OXTRange t_range;
    // AL_2015-05-07: [[ Bug 15331 ]] Pass in correct code unit range as OXTStringUnmapGraphemeIndices doesn't clamp.
    OXTStringUnmapGraphemeIndices(p_needle, OXTRangeMake(0, OXTStringGetLength(p_needle)), t_range);
    if (t_range . length != 1)
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("needle must be a single char"), nil);
        return;
    }
    
    OXTAutoPointer<OXTTextChunkIterator> tci =
            OXTChunkCreateTextChunkIterator(p_target, nil, kOXTChunkTypeCharacter, nil, nil, kOXTStringOptionCompareExact);
    if (!tci)
        return;
    r_output = tci -> IsAmong(p_needle);
}

extern "C" OXT_DLLEXPORT_DEF void OXTCharFetchCharRangeOf(index_t p_start, index_t p_finish, OXTStringRef p_target, OXTStringRef& r_output)
{
    uindex_t t_start, t_count;
    if (!OXTChunkGetExtentsOfGraphemeChunkByRangeInRange(p_target, nil, p_start, p_finish, true, false, false, t_start, t_count))
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("chunk index out of range"), nil);
        return;
    }
    
    OXTCharEvaluateChunk(p_target, OXTRangeMake(t_start, t_count), r_output);
}

extern "C" OXT_DLLEXPORT_DEF void OXTCharStoreCharRangeOf(OXTStringRef p_value, index_t p_start, index_t p_finish, OXTStringRef& x_target)
{
    uindex_t t_start, t_count;
    if (!OXTChunkGetExtentsOfGraphemeChunkByRangeInRange(x_target, nil, p_start, p_finish, true, false, false, t_start, t_count))
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("chunk index out of range"), nil);
        return;
    }
    
    OXTCharStoreChunk(x_target, p_value, OXTRangeMake(t_start, t_count), p_value);
}

extern "C" OXT_DLLEXPORT_DEF void OXTCharFetchCharOf(index_t p_index, OXTStringRef p_target, OXTStringRef& r_output)
{
    OXTCharFetchCharRangeOf(p_index, p_index, p_target, r_output);
}

extern "C" OXT_DLLEXPORT_DEF void OXTCharStoreCharOf(OXTStringRef p_value, index_t p_index, OXTStringRef& x_target)
{
    OXTCharStoreCharRangeOf(p_value, p_index, p_index, x_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTCharEvalOffsetOfCharsInRange(bool p_is_last, OXTStringRef p_needle, OXTStringRef p_target, OXTRange p_range, uindex_t& r_output)
{
    uindex_t t_offset;
    t_offset = 0;
	if (OXTStringIsEmpty(p_needle))
	{
		r_output = 0;
		return;
	}

	OXTRange t_range;
	if (p_range . length == UINDEX_MAX)
	{
		OXTStringMapGraphemeIndices(p_target, OXTRangeMake(p_range . offset, 1), t_range);
		t_range . length = UINDEX_MAX;
	}
	else
		OXTStringMapGraphemeIndices(p_target, p_range, t_range);
        
	bool t_found;
	if (p_is_last)
		t_found = OXTStringLastIndexOfStringInRange(p_target, p_needle, t_range, kOXTStringOptionCompareExact, t_offset);
	else
		t_found = OXTStringFirstIndexOfStringInRange(p_target, p_needle, t_range, kOXTStringOptionCompareExact, t_offset);
        
	if (!t_found)
	{
		r_output = 0;
		return;
	}

	// correct output index
	t_offset -= t_range . offset;
	t_offset++;

    OXTRange t_output_range;
    OXTStringUnmapGraphemeIndices(p_target, OXTRangeMake(t_offset, 1), t_output_range);

	r_output = t_output_range . offset + p_range . offset;
}

extern "C" OXT_DLLEXPORT_DEF void OXTCharEvalOffsetOfChars(bool p_is_last, OXTStringRef p_needle, OXTStringRef p_target, uindex_t& r_output)
{
    OXTCharEvalOffsetOfCharsInRange(p_is_last, p_needle, p_target, OXTRangeMake(0, UINDEX_MAX), r_output);
}

extern "C" OXT_DLLEXPORT_DEF void OXTCharEvalOffsetOfCharsAfter(bool p_is_last, OXTStringRef p_needle, index_t p_after, OXTStringRef p_target, uindex_t& r_output)
{
    uindex_t t_start, t_count;
    if (!OXTChunkGetExtentsOfGraphemeChunkByExpressionInRange(p_target, nil, p_after, true, true, false, t_start, t_count) && p_after != 0)
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("chunk index out of range"), nil);
        return;
    }
    
    OXTCharEvalOffsetOfCharsInRange(p_is_last, p_needle, p_target, OXTRangeMake(t_start + t_count, UINDEX_MAX), r_output);
}

extern "C" OXT_DLLEXPORT_DEF void OXTCharEvalOffsetOfCharsBefore(bool p_is_first, OXTStringRef p_needle, index_t p_before, OXTStringRef p_target, uindex_t& r_output)
{
    uindex_t t_start, t_count;
    if (!OXTChunkGetExtentsOfGraphemeChunkByExpressionInRange(p_target, nil, p_before, true, false, true, t_start, t_count))
    {
        OXTErrorCreateAndThrow(kOXTGenericErrorTypeInfo, "reason", OXTSTR("chunk index out of range"), nil);
        return;
    }

    OXTCharEvalOffsetOfCharsInRange(!p_is_first, p_needle, p_target, OXTRangeMake(0, t_start), r_output);
}

extern "C" OXT_DLLEXPORT_DEF void OXTCharEvalContains(OXTStringRef p_source, OXTStringRef p_needle, bool& r_result)
{
    r_result = OXTStringContains(p_source, p_needle, kOXTStringOptionCompareExact);
}

extern "C" OXT_DLLEXPORT_DEF void OXTCharEvalBeginsWith(OXTStringRef p_source, OXTStringRef p_prefix, bool& r_result)
{
    r_result = OXTStringBeginsWith(p_source, p_prefix, kOXTStringOptionCompareExact);
}

extern "C" OXT_DLLEXPORT_DEF void OXTCharEvalEndsWith(OXTStringRef p_source, OXTStringRef p_suffix, bool& r_result)
{
    r_result = OXTStringEndsWith(p_source, p_suffix, kOXTStringOptionCompareExact);
}

extern "C" OXT_DLLEXPORT_DEF void OXTCharEvalNewlineCharacter(OXTStringRef& r_output)
{
    OXTStringFormat(r_output, "\n");
}

extern "C" OXT_DLLEXPORT_DEF void OXTCharFetchFirstCharOf(OXTStringRef p_target, OXTStringRef& r_output)
{
    OXTCharFetchCharOf(1, p_target, r_output);
}

extern "C" OXT_DLLEXPORT_DEF void OXTCharStoreFirstCharOf(OXTStringRef p_value, OXTStringRef& x_target)
{
    OXTCharStoreCharOf(p_value, 1, x_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTCharFetchLastCharOf(OXTStringRef p_target, OXTStringRef& r_output)
{
    OXTCharFetchCharOf(-1, p_target, r_output);
}

extern "C" OXT_DLLEXPORT_DEF void OXTCharStoreLastCharOf(OXTStringRef p_value, OXTStringRef& x_target)
{
    OXTCharStoreCharOf(p_value, -1, x_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTCharExecDeleteCharRangeOf(index_t p_start, index_t p_finish, OXTStringRef& x_target)
{
    OXTCharStoreCharRangeOf(kOXTEmptyString, p_start, p_finish, x_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTCharExecDeleteCharOf(index_t p_index, OXTStringRef& x_target)
{
    OXTCharStoreCharOf(kOXTEmptyString, p_index, x_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTCharExecDeleteFirstCharOf(OXTStringRef& x_target)
{
    OXTCharExecDeleteCharOf(1, x_target);
}

extern "C" OXT_DLLEXPORT_DEF void OXTCharExecDeleteLastCharOf(OXTStringRef& x_target)
{
    OXTCharExecDeleteCharOf(-1, x_target);
}

// Iterate syntax methods have special calling convention at the moment:
//
// Post assignment of out / inout variables only occurs if the method returns true.
// If the method returns false, then it means iteration has finished *not* that an
// error has been thrown.
//
// This means that the iterand out binding will not be updated on the final test
// of the loop which means that:
//   repeat for each char tChar in tVar
//   end repeat
// Will result in tChar containing the value it had at the point of end repeat.
extern "C" OXT_DLLEXPORT_DEF bool OXTCharRepeatForEachChar(void*& x_iterator, OXTStringRef& r_iterand, OXTStringRef p_string)
{ 
    uindex_t t_offset;
    t_offset = (uindex_t)(uintptr_t)x_iterator;
    
    uindex_t t_length =
            OXTStringGetLength(p_string);
    if (t_offset == t_length)
        return false;

    uindex_t t_next =
            OXTStringGraphemeBreakIteratorAdvance(p_string,
                                                 t_offset);
    if (t_next == (uindex_t)-1)
        t_next = t_length;
    
    if (!OXTStringCopySubstring(p_string,
                               OXTRangeMake(t_offset, t_next - t_offset),
                               r_iterand))
    {
        return false;
    }
    
    x_iterator = (void *)(uintptr_t)t_next;
    
    return true;
}

extern "C" OXT_DLLEXPORT_DEF void
OXTStringExecReverseCharsOf(OXTStringRef &x_string)
{
    OXTStringRef t_reversed = nullptr;
    if (!OXTStringCopyReversed(x_string, t_reversed))
        return;
    OXTValueAssign(x_string, t_reversed);
}

////////////////////////////////////////////////////////////////

extern "C" OXT_DLLEXPORT_DEF void OXTStringEvalCodeOfChar(OXTStringRef p_string, uinteger_t& r_code)
{
    uindex_t t_length;
    t_length = OXTStringGetLength(p_string);
    if (t_length == 0 || t_length > 2)
        goto notacodepoint_exit;
    
    codepoint_t t_code;
    t_code = OXTStringGetCodepointAtIndex(p_string, 0);
    if (t_length > 1 &&
        t_code < 65536)
        goto notacodepoint_exit;
    
    r_code = t_code;
    
    return;
    
notacodepoint_exit:
    OXTErrorThrowGeneric(OXTSTR("not a single code character"));
}

extern "C" OXT_DLLEXPORT_DEF void OXTStringEvalCharWithCode(uinteger_t p_code, OXTStringRef& r_string)
{
    if (p_code >= 1 << 21)
    {
        OXTErrorThrowGeneric(OXTSTR("code out of range"));
        return;
    }
    
    if (p_code >= 1 << 16)
    {
        unichar_t t_codeunits[2];
        t_codeunits[0] =  unichar_t((p_code - 0x10000) >> 10) + 0xD800;
        t_codeunits[1] = unichar_t((p_code - 0x10000) & 0x3FF) + 0xDC00;
        OXTStringCreateWithChars(t_codeunits, 2, r_string);
        return;
    }
    
    unichar_t t_codeunit;
    t_codeunit = (unichar_t)p_code;
    OXTStringCreateWithChars(&t_codeunit, 1, r_string);
}

////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" bool com_livecode_char_Initialize(void)
{
    return true;
}

extern "C" void com_livecode_char_Finalize(void)
{
}

////////////////////////////////////////////////////////////////////////////////////////////////////
