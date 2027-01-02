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
#include "foundation-chunk.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "oxterror.h"

#include "scriptpt.h"
#include "util.h"

#include "exec-strings.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

struct OXTChunkCountState
{
    OXTStringRef string;
    Chunk_term chunk;
    OXTExecContext *ctxt;
};

// AL-2015-02-10: [[ Bug 14532 ]] Allow chunks to be counted in a given range, to prevent substring copying in text chunk resolution.
void OXTStringsCountChunksInRange(OXTExecContext& ctxt, Chunk_term p_chunk_type, OXTStringRef p_string, OXTRange p_range, uinteger_t& r_count)
{
    if (p_range . length == 0 || p_range . offset > OXTStringGetLength(p_string))
    {
        r_count = 0;
        return;
    }
    
    // OXT-Beyond: the string knows, or finds out, how many it has.
    switch (p_chunk_type)
    {
        case CT_CHARACTER:
            r_count = OXTStringCountChars(p_string, kOXTCharChunkTypeGrapheme, p_range);
            return;
        case CT_CODEPOINT:
            r_count = OXTStringCountChars(p_string, kOXTCharChunkTypeCodepoint, p_range);
            return;
        case CT_CODEUNIT:
            r_count = OXTStringCountChars(p_string, kOXTCharChunkTypeCodeunit, p_range);
            return;
        default:
            break;
    }

    OXTAutoPointer<OXTTextChunkIterator> tci;
    tci = OXTStringsTextChunkIteratorCreateWithRange(ctxt, p_string, p_range, p_chunk_type);
    if (!tci)
    {
        r_count = 0;
        return;
    }
    
    r_count = tci -> CountChunks();
}

void OXTStringsCountChunks(OXTExecContext& ctxt, Chunk_term p_chunk_type, OXTStringRef p_string, uinteger_t& r_count)
{
    OXTStringsCountChunksInRange(ctxt, p_chunk_type, p_string, OXTRangeMake(0, OXTStringGetLength(p_string)), r_count);
}

uinteger_t OXTStringsCountChunkCallback(void *context, OXTRange *p_range)
{
    OXTChunkCountState *t_state = static_cast<OXTChunkCountState *>(context);
    uinteger_t t_count;
    if (p_range != nil)
        OXTStringsCountChunksInRange(*t_state -> ctxt, t_state -> chunk, t_state -> string, *p_range, t_count);
    else
        OXTStringsCountChunks(*t_state -> ctxt, t_state -> chunk, t_state -> string, t_count);
    return t_count;
}

////////////////////////////////////////////////////////////////////////////////

void OXTStringsSkipWord(OXTExecContext& ctxt, OXTStringRef p_string, bool p_skip_spaces, uindex_t& x_offset)
{
    OXTChunkSkipWord(p_string, ctxt . GetLineDelimiter(), ctxt . GetStringComparisonType(), p_skip_spaces, x_offset);
}

// AL-2015-02-10: [[ Bug 14532 ]] Allow chunk extents to be counted in a given range, to prevent substring copying in text chunk resolution.
void OXTStringsGetExtentsByOrdinalInRange(OXTExecContext& ctxt, Chunk_term p_chunk_type, Chunk_term p_ordinal_type, OXTValueRef p_string, OXTRange *p_range, uinteger_t& r_first, uinteger_t& r_chunk_count)
{
    uinteger_t t_count = 0;
    switch (p_ordinal_type)
    {
        case CT_ANY:
        case CT_LAST:
        case CT_MIDDLE:
            if (OXTValueGetTypeCode(p_string) == kOXTValueTypeCodeData)
                t_count = p_range != nil ? p_range -> length : OXTDataGetLength((OXTDataRef)p_string);
            else
            {
                if (p_range != nil)
                    OXTStringsCountChunksInRange(ctxt, p_chunk_type, (OXTStringRef)p_string, *p_range, t_count);
                else
                    OXTStringsCountChunks(ctxt, p_chunk_type, (OXTStringRef)p_string, t_count);
            }
            
            // AL-2015-04-09: [[ Bug 15156 ]] Prevent underflow of r_first
            if (t_count == 0)
            {
                r_first = 0;
                r_chunk_count = 0;
                return;
            }
            
            if (p_ordinal_type == CT_ANY)
                r_first = OXTU_any(t_count);
            else if (p_ordinal_type == CT_LAST)
                r_first = t_count - 1;
            else
                r_first = t_count / 2;
            break;
        case CT_FIRST:
        case CT_SECOND:
        case CT_THIRD:
        case CT_FOURTH:
        case CT_FIFTH:
        case CT_SIXTH:
        case CT_SEVENTH:
        case CT_EIGHTH:
        case CT_NINTH:
        case CT_TENTH:
            r_first = p_ordinal_type - CT_FIRST;
            break;
        default:
            // SN-2014-12-15: [[ Bug 14211 ]] bad extents shoudl throw an error. It was returning
            //  a non-initialised value in 6.7.
            fprintf(stderr, "OXTChunk: ERROR bad extents\n");
            ctxt . LegacyThrow(EE_CHUNK_BADEXTENTS);
            return;
	}

    r_chunk_count = 1;
}

// AL-2015-02-10: [[ Bug 14532 ]] Allow chunk extents to be counted in a given range, to prevent substring copying in text chunk resolution.
void OXTStringsGetExtentsByRangeInRange(OXTExecContext& ctxt, Chunk_term p_chunk_type, int64_t p_first, int64_t p_last, OXTValueRef p_string, OXTRange *p_range, int64_t& r_first, int64_t& r_chunk_count)
{
    OXTChunkCountCallback *t_callback;
    void *t_context;
    OXTChunkCountState t_state;
    if (OXTValueGetTypeCode(p_string) == kOXTValueTypeCodeData)
    {
        t_callback = OXTChunkCountByteChunkCallback;
        t_context = &p_string;
    }
    else if (p_chunk_type == CT_CODEUNIT)
    {
        t_callback = OXTChunkCountCodeunitChunkCallback;
        t_context = &p_string;
    }
    else
    {
        t_state . string = (OXTStringRef)p_string;
        t_state . chunk = p_chunk_type;
        t_state . ctxt = &ctxt;
        t_callback = OXTStringsCountChunkCallback;
        t_context = &t_state;
    }
    
    // (It always gives some where they need not be there)
    (void)OXTChunkGetExtentsByRangeInRange(false, false, false, p_first, p_last, t_callback, t_context, p_range, r_first, r_chunk_count);
}

// The range of the parts of a text that has p_count of them from the one after p_first on. (A text
// has no room for more than fit in it)
static OXTRange chunk_range(int64_t p_first, int64_t p_count)
{
    uindex_t t_first = (uindex_t)OXTMin(p_first, (int64_t)UINDEX_MAX);
    return OXTRangeMake(t_first, (uindex_t)OXTMin(p_count, (int64_t)(UINDEX_MAX - t_first)));
}

// AL-2015-02-10: [[ Bug 14532 ]] Allow chunk extents to be counted in a given range, to prevent substring copying in text chunk resolution.

// The chars of p_string that a chunk of it is looked for in: p_range, which ends at p_end
static bool copy_chunk_range(OXTStringRef p_string, OXTRange p_range, uindex_t p_end, OXTStringRef& r_string)
{
    if (p_range . offset == 0 && p_end >= OXTStringGetLength(p_string))
    {
        r_string = OXTValueRetain(p_string);
        return true;
    }
    return OXTStringCopySubstring(p_string, p_range, r_string);
}

// AL-2015-02-10: [[ Bug 14532 ]] Allow chunk marking in a given range, to prevent substring copying in text chunk resolution.
void OXTStringsMarkTextChunkInRange(OXTExecContext& ctxt, OXTStringRef p_string, OXTRange p_range, Chunk_term p_chunk_type, int64_t p_first, int64_t p_count, int64_t& r_start, int64_t& r_end, bool p_whole_chunk, bool p_further_chunks, bool p_include_chars, int64_t& r_add)
{
    r_add = 0;
    if (p_count == 0 && p_chunk_type != CT_CHARACTER && p_chunk_type != CT_WORD)
    {
        r_start = 0;
        r_end = 0;
        return;
    }
    
    uindex_t t_string_length;
    t_string_length = OXTStringGetLength(p_string);
    uindex_t t_length = p_range . offset + p_range . length > t_string_length ? t_string_length : p_range . offset + p_range . length;
    
    if (t_length == 0)
    {
        r_start = 0;
        r_end = 0;
        r_add = p_first;
        return;
    }
    
    uindex_t t_end_index = t_length - 1;
    uindex_t t_offset = p_range . offset;
    
    switch (p_chunk_type)
    {
        case CT_LINE:
        case CT_ITEM:
        {
            OXTStringRef t_line_delimiter = ctxt . GetLineDelimiter();
            OXTStringRef t_item_delimiter = ctxt . GetItemDelimiter();
            
            OXTStringRef t_delimiter = (p_chunk_type == CT_LINE) ? t_line_delimiter : t_item_delimiter;
            OXTRange t_found_range;
            
            // calculate the start of the (p_first)th line or item
            while (p_first && OXTStringFind(p_string, OXTRangeMakeMinMax(t_offset, t_length), t_delimiter, ctxt . GetStringComparisonType(), &t_found_range))
            {
                p_first--;
                t_offset = t_found_range . offset + t_found_range . length;
            }
            
            // if we couldn't find enough delimiters, set r_add to the number of
            // additional delimiters required and set the offset to the end
            if (p_first > 0)
            {
                t_offset = t_length;
                r_add = p_first;
            }
            
            r_start = t_offset;
            
            // calculate the length of the next p_count lines / items
            while (p_count--)
            {
                if (t_offset > t_end_index || !OXTStringFind(p_string, OXTRangeMakeMinMax(t_offset, t_length), t_delimiter, ctxt . GetStringComparisonType(), &t_found_range))
                {
                    r_end = t_length;
                    break;
                }
                if (p_count == 0)
                    r_end = t_found_range . offset;
                else
                    t_offset = t_found_range . offset + t_found_range . length;
            }
            
            if (p_whole_chunk && !p_further_chunks)
            {
                // AL-2014-10-15: [[ Bug 13680 ]] Make sure the previously found delimiter's length is used to adjust the string offsets.
                
                // Wholechunk operations need additional processing of mark indices to preserve the presence or otherwise of trailing delimiters.
                // If we found a trailing delimiter for this item or line, make sure it is included in the mark.
                // e.g. mark item 3 of a,b,c, -> a,b,(c,) so that delete item 3 of a,b,c, -> a,b,
                
	            if (r_end >= 0 && (uindex_t) r_end < t_length)
                    r_end += t_found_range . length;
                // If we didn't, and this operation does not force additional delimiters, then include the previous delimiter in the mark.
                // e.g. mark item 3 of a,b,c -> a,b(,c) so that delete item 3 of a,b,c -> a,b
                else if ((uindex_t)r_start > p_range . offset && !r_add)
                    r_start -= t_found_range . length;
            }
        }
            break;
        
        case CT_PARAGRAPH:
        {
            uindex_t t_pg_offset;
            bool t_pg_found, t_newline_found;
            
            // calculate the start of the (p_first)th paragraph
            while (p_first)
            {
                t_pg_offset = t_offset;
                t_newline_found = OXTStringFirstIndexOfCharInRange(p_string, '\n', OXTRangeMakeMinMax(t_offset, t_length), kOXTCompareExact, t_offset);
                // AL-2014-07-21: [[ Bug 12162 ]] Ignore PS when calculating paragraph chunk.                
                t_pg_found = false; /*OXTStringFirstIndexOfChar(p_string, 0x2029, t_pg_offset, kOXTCompareExact, t_pg_offset);*/
                
                if (!t_newline_found && !t_pg_found)
                    break;
                t_offset = OXTU_min(t_newline_found ? t_offset : UINDEX_MAX, t_pg_found ? t_pg_offset : UINDEX_MAX);
                p_first--;
                t_offset++;
            }
            
            // if we couldn't find enough delimiters, set r_add to the number of
            // additional delimiters required and set the offset to the end
            if (p_first > 0)
            {
                t_offset = t_length;
                r_add = p_first;
            }
                
            r_start = t_offset;
            
            // calculate the length of the next p_count paragraphs
            while (p_count--)
            {
                t_pg_offset = t_offset;
                // AL-2014-05-26: [[ Bug 12527 ]] Make sure both newline and pg char are found if both present
                if (t_offset <= t_end_index)
                {
                    t_newline_found = OXTStringFirstIndexOfCharInRange(p_string, '\n', OXTRangeMakeMinMax(t_offset, t_length), kOXTCompareExact, t_offset);
                    t_pg_found = OXTStringFirstIndexOfCharInRange(p_string, 0x2029, OXTRangeMakeMinMax(t_pg_offset, t_length), kOXTCompareExact, t_pg_offset);
                }
                else
                {
                    t_newline_found = false;
                    t_pg_found = false;
                }
                
                if (!t_newline_found && !t_pg_found)
                {
                    r_end = t_length;
                    break;
                }
                
                t_offset = OXTU_min(t_newline_found ? t_offset : UINDEX_MAX, t_pg_found ? t_pg_offset : UINDEX_MAX);
                
                if (p_count == 0)
                    r_end = t_offset;
                else
                    t_offset++;
            }
            
            if (p_whole_chunk && !p_further_chunks)
            {
	            if (r_end >= 0 && (uindex_t) r_end < t_length)
                    r_end++;
                else if ((uindex_t)r_start > p_range . offset && !r_add)
                    r_start--;
            }
        }
            break;

        case CT_SENTENCE:
        case CT_TRUEWORD:
        {
            OXTAutoStringRef t_string;
            if (!copy_chunk_range(p_string, p_range, t_length, &t_string))
            {
                // (Nothing is found, and the script is told)
                r_start = r_end = t_offset;
                ctxt . Throw();
                return;
            }
            
            // Resolve the indices
            OXTRange t_range, t_cu_range;
            bool t_success;
            t_range = chunk_range(p_first, p_count);
            if (p_chunk_type == CT_SENTENCE)
                t_success = OXTStringMapSentenceIndices(*t_string, kOXTLocaleBasic, t_range, t_cu_range);
            else
                t_success = OXTStringMapTrueWordIndices(*t_string, kOXTLocaleBasic, t_range, t_cu_range);
            if (!t_success)
            {
                t_cu_range = OXTRangeMake(0, 0);
                OXTOrTellIfNoMemory(false);
            }
                
            r_start = (int64_t)t_offset + t_cu_range.offset;
            r_end = r_start + t_cu_range.length;
        }
            break;
            
        case CT_WORD:
        {

            // if there are consecutive spaces at the beginning, skip them
            while (OXTUnicodeIsWhitespace(OXTStringGetCharAtIndex(p_string, t_offset)))
                t_offset++;
            
            // calculate the start of the (p_first)th word
            while (p_first-- && t_offset < t_length)
            {
                OXTStringsSkipWord(ctxt, p_string, true, t_offset);
            }
            
            // AL-2015-03-05: [[ Bug 14812 ]] Make sure t_offset doesn't overrun t_length
            r_start = OXTMin(t_offset, t_length);
            
            while (p_count-- && t_offset < t_length)
            {
                OXTStringsSkipWord(ctxt, p_string, p_count != 0, t_offset);
            }
            
            // AL-2015-03-05: [[ Bug 14812 ]] Make sure t_offset doesn't overrun t_length
            r_end = OXTMin(t_offset, t_length);
            
            if (p_whole_chunk && !p_further_chunks)
            {
	            while (r_end >= 0 && (uindex_t) r_end < t_length && OXTUnicodeIsWhitespace(OXTStringGetCharAtIndex(p_string, r_end)))
                    r_end++;
                // AL-2014-09-29: [[ Bug 13550 ]] Only delete preceding whitespace if wholechunks is true
                //  and word chunk range goes to the end of the string. 
	            if (r_end >= 0 && (uindex_t) r_end == t_length)
                {
                    while ((uindex_t)r_start > p_range . offset && OXTUnicodeIsWhitespace(OXTStringGetCharAtIndex(p_string, r_start - 1)))
                        r_start--;
                }
                return;
            }
            
            // ignore whitespace at the end
            while (r_end > r_start && OXTUnicodeIsWhitespace(OXTStringGetCharAtIndex(p_string, r_end - 1)))
                r_end--;
        }
            break;
            
        case CT_TOKEN:
        {
            OXTAutoStringRef t_string;
            if (!copy_chunk_range(p_string, p_range, t_length, &t_string))
            {
                // (Nothing is found, and the script is told)
                r_start = r_end = t_offset;
                ctxt . Throw();
                return;
            }
            
            OXTScriptPoint sp(*t_string);
            OXTErrorsLocked t_locked;
            
            Parse_stat ps = sp.nexttoken();
            
            while (p_first-- && ps != PS_ERROR && ps != PS_EOF)
                ps = sp.nexttoken();

            // AL-2015-05-01: [[ Bug 15309 ]] r_start and r_end are absolute indices, so they
            //  need to be corrected by the initial string offset.
            r_start = sp . getindex() + t_offset;
            while (--p_count && ps != PS_ERROR && ps != PS_EOF)
                ps = sp.nexttoken();
            
            r_end = sp . getindex() + OXTStringGetLength(sp.gettoken_stringref()) + t_offset;
        }
            break;
            
        case CT_CHARACTER:
        case CT_CODEPOINT:
            if (p_include_chars)
            {
                OXTAutoStringRef t_string;
                if (!copy_chunk_range(p_string, p_range, t_length, &t_string))
                {
                    // (Nothing is found, and the script is told)
                    r_start = r_end = t_offset;
                    ctxt . Throw();
                    return;
                }
                
                // Resolve the indices
                OXTRange t_cp_range, t_cu_range;
                t_cp_range = chunk_range(p_first, p_count);
                if (!OXTStringMapIndices(*t_string, p_chunk_type == CT_CHARACTER ? kOXTCharChunkTypeGrapheme : kOXTCharChunkTypeCodepoint, t_cp_range, t_cu_range))
                {
                    r_start = r_end = t_offset;
                    ctxt . Throw();
                    return;
                }
        
                r_start = (int64_t)t_offset + t_cu_range.offset;
                r_end = r_start + t_cu_range.length;
            }
            break;
        case CT_CODEUNIT:
        case CT_BYTE:
            if (p_include_chars)
            {
                r_start = p_first + t_offset;
                r_end = r_start + p_count;
            }
            break;
        default:
            OXTAssert(false);
    }
    
    // Ensure the indices are in range
    OXTAssert(r_start >= 0 && r_end >= 0);
    r_start = OXTMin(r_start, (int64_t)t_length);
    r_end = OXTMin(r_end, (int64_t)t_length);
}

////////////////////////////////////////////////////////////////////////////////

void OXTStringsAddChunks(OXTExecContext& ctxt, Chunk_term p_chunk_type, int64_t p_to_add, OXTMarkedText& x_text)
{
    if ((p_chunk_type != CT_ITEM && p_chunk_type != CT_LINE) || p_to_add == 0)
        return;

    // (A text has no room for more, which is an error below)
    uindex_t t_to_add = (uindex_t)OXTMin(p_to_add, (int64_t)UINDEX_MAX);

    OXTStringRef t_delimiter;
    t_delimiter = p_chunk_type == CT_LINE ? ctxt . GetLineDelimiter() : ctxt . GetItemDelimiter();
    
    // OXT-Beyond: all of them go in at once. One after the other, each moves
    // what is behind it again, and "put 1 into line 1000000 of tText" took ten
    // seconds.
    OXTAutoStringRef t_string;
    if (!OXTStringMutableCopy((OXTStringRef)x_text . text, &t_string) ||
        !OXTStringPad(*t_string, x_text . finish, t_to_add, t_delimiter) ||
        !t_string . MakeImmutable())
    {
        ctxt . Throw();
        return;
    }
    
    // (The items that a new line needs go in right behind the new lines)
    if (x_text . changed == 0)
        x_text . added = x_text . finish;
    x_text . behind = OXTStringGetLength((OXTStringRef)x_text . text) - x_text . finish;
    OXTValueAssign(x_text . text, (OXTValueRef)*t_string);
    
    // SN-2014-09-03: [[ Bug 13314 ]] The line delimiter might be more than 1 character-long
    x_text . start += OXTStringGetLength(t_delimiter) * t_to_add;
    x_text . finish += OXTStringGetLength(t_delimiter) * t_to_add;
    
    // the text has changed
    // SN-2014-09-03: [[ Bug 13314 ]] OXTMarkedText::changed updated to store the number of chars appended
    // SN-2015-05-05: [[ Bug 15315 ]] put "hello" into item 2 of line 4 of ...
    //  will add twice chunk delimiters, and we want to keep the count
    //  (see note for bug 15315 in OXTInterfaceExecPutIntoField).
    x_text . changed += t_to_add * OXTStringGetLength(t_delimiter);
}

void OXTStringsEvalTextChunk(OXTExecContext& ctxt, OXTMarkedText p_source, OXTStringRef& r_string)
{
    if (p_source . text == nil)
        return;

    // The incoming indices are for codeunits
    OXTRange t_cu_range;
    t_cu_range = OXTRangeMakeMinMax(p_source . start, p_source . finish);
    
    if (OXTStringCopySubstring((OXTStringRef)p_source . text, t_cu_range, r_string))
        return;
    
    ctxt . Throw();
}

void OXTStringsEvalByteChunk(OXTExecContext& ctxt, OXTMarkedText p_source, OXTDataRef& r_bytes)
{
    // If the text is not a data ref at this point, then something has gone wrong.
    OXTAssert(OXTValueGetTypeCode(p_source . text) == kOXTValueTypeCodeData);

    // MW-2014-04-11: [[ Bug 12179 ]] Use a subrange copy - previously clamping wasn't being
    //   performed.
    if (OXTDataCopyRange((OXTDataRef)p_source . text, OXTRangeMakeMinMax(p_source . start, p_source . finish), r_bytes))
        return;
    
    ctxt . Throw();
}

// The bytes of a marked text, where it is not data already. Without memory for them nothing is
// marked, and the script is told
static bool OXTStringsMakeMarkData(OXTExecContext& ctxt, OXTMarkedText& x_mark)
{
    // AL-2014-09-10: [[ Bug 13400 ]] Keep marked strings the correct type where possible
    if (OXTValueGetTypeCode(x_mark . text) == kOXTValueTypeCodeData)
        return true;
    
    OXTAutoDataRef t_data;
    if (!ctxt . ConvertToData((OXTStringRef)x_mark . text, &t_data))
    {
        x_mark . finish = x_mark . start;
        ctxt . Throw();
        return false;
    }
    
    OXTValueRelease(x_mark . text);
    x_mark . text = OXTValueRetain(*t_data);
    return true;
}

void OXTStringsMarkTextChunkByRange(OXTExecContext& ctxt, Chunk_term p_chunk_type, int64_t p_first, int64_t p_last, bool p_force, bool p_whole_chunk, bool p_further_chunks, OXTMarkedText& x_mark)
{
    // The incoming indices are for codeunits
    OXTRange t_cu_range;
    t_cu_range = OXTRangeMakeMinMax(x_mark . start, x_mark . finish);

    int64_t t_first = 0, t_chunk_count = 0;
    OXTStringsGetExtentsByRangeInRange(ctxt, p_chunk_type, p_first, p_last, x_mark . text, &t_cu_range, t_first, t_chunk_count);

    int64_t t_add;
    int64_t t_start, t_end;
    OXTStringsMarkTextChunkInRange(ctxt, (OXTStringRef)x_mark . text, t_cu_range, p_chunk_type, t_first, t_chunk_count, t_start, t_end, p_whole_chunk, p_further_chunks, true, t_add);
    
    x_mark . start = (uint32_t)t_start;
    x_mark . finish = (uint32_t)t_end;

    if (p_force)
        OXTStringsAddChunks(ctxt, p_chunk_type, t_add, x_mark);
}

void OXTStringsMarkTextChunkByOrdinal(OXTExecContext& ctxt, Chunk_term p_chunk_type, Chunk_term p_ordinal_type, bool p_force, bool p_whole_chunk, bool p_further_chunks, OXTMarkedText& x_mark)
{
    // The incoming indices are for codeunits
    OXTRange t_cu_range;
    t_cu_range = OXTRangeMakeMinMax(x_mark . start, x_mark . finish);
    
    uinteger_t t_first = 0, t_chunk_count = 0;
    OXTStringsGetExtentsByOrdinalInRange(ctxt, p_chunk_type, p_ordinal_type, x_mark . text, &t_cu_range, t_first, t_chunk_count);
    
    // SN-2014-12-15: [[ Bug 14211 ]] OXTStringsGetExtensByOrdinal may throw an error.
    // The release of x_mark.text will be done in OXTChunk::evalobjectchunk
    if (ctxt . HasError())
        return;
    
    int64_t t_add;
    int64_t t_start, t_end;
    OXTStringsMarkTextChunkInRange(ctxt, (OXTStringRef)x_mark . text, t_cu_range, p_chunk_type, t_first, t_chunk_count, t_start, t_end, p_whole_chunk, p_further_chunks, true, t_add);
    

    // AL-2015-02-25: [[ Bug 14532 ]] Set the mark to the correct indices -
    //  those returned from MarkTextChunkInRange are absolute.
    x_mark . start = (uint32_t)t_start;
    x_mark . finish = (uint32_t)t_end;

    if (p_force)
        OXTStringsAddChunks(ctxt, p_chunk_type, t_add, x_mark);
}

// OXT-Beyond: the number of the part of a marked text that "any" takes, or 0 if it has none.
// (Bytes are counted in the data that the text is as bytes, which it is from then on)
uinteger_t OXTStringsChooseAnyChunk(OXTExecContext& ctxt, Chunk_term p_chunk_type, OXTMarkedText& x_mark)
{
    OXTRange t_range = OXTRangeMakeMinMax(x_mark . start, x_mark . finish);
    if (p_chunk_type == CT_BYTE && !OXTStringsMakeMarkData(ctxt, x_mark))
        return 0;

    uinteger_t t_first = 0, t_count = 0;
    OXTStringsGetExtentsByOrdinalInRange(ctxt, p_chunk_type, CT_ANY, x_mark . text, &t_range, t_first, t_count);
    return t_count == 0 ? 0 : t_first + 1;
}

// OXT-Beyond: "byte N of <a chunk of text>" read (not put into) is byte N
// of that chunk's own text, as "byte N of (<the chunk>)" is. The bytes of
// text are its native encoding, and a character the native encoding does
// not have, or a character of more than one code unit (an emoji, a flag,
// a letter with an accent of its own), is fewer bytes than code units, so
// the code unit offsets of the outer chunk are not byte offsets of the
// whole text converted: "byte 1 of codepoint 2 of char 2" of text with a
// flag in it read a byte from the end of the text (neville, openxtalk.org
// p=27546; LiveCode bug 22651). The marked chunk becomes the text marked,
// whole. Text all of whose characters are native is one byte to a code
// unit, and gives the bytes it gave before; so does data, and text with no
// outer chunk (the mark is the whole text), which this leaves as they are.
void OXTStringsMarkTextOfChunkForBytes(OXTExecContext& ctxt, OXTMarkedText& x_mark)
{
    if (OXTValueGetTypeCode(x_mark . text) == kOXTValueTypeCodeData)
        return;

    OXTAutoStringRef t_string;
    if (!ctxt . ConvertToString(x_mark . text, &t_string))
        return;

    uindex_t t_length;
    t_length = OXTStringGetLength(*t_string);
    if (x_mark . start == 0 && x_mark . finish >= t_length)
        return;

    uindex_t t_start, t_finish;
    t_start = OXTMin(x_mark . start, t_length);
    t_finish = OXTMin(OXTMax(x_mark . finish, t_start), t_length);

    OXTAutoStringRef t_chunk;
    if (!OXTStringCopySubstring(*t_string, OXTRangeMakeMinMax(t_start, t_finish), &t_chunk))
        return;

    OXTValueRelease(x_mark . text);
    x_mark . text = OXTValueRetain(*t_chunk);
    x_mark . start = 0;
    x_mark . finish = OXTStringGetLength(*t_chunk);
}

void OXTStringsMarkBytesOfTextByRange(OXTExecContext& ctxt, int64_t p_first, int64_t p_last, OXTMarkedText& x_mark)
{
    // The incoming indices are for codeunits
    OXTRange t_cu_range;
    t_cu_range = OXTRangeMakeMinMax(x_mark . start, x_mark . finish);
    
    if (!OXTStringsMakeMarkData(ctxt, x_mark))
        return;
    
    int64_t t_first = 0, t_chunk_count = 0;
    OXTStringsGetExtentsByRangeInRange(ctxt, CT_BYTE, p_first, p_last, x_mark . text, &t_cu_range, t_first, t_chunk_count);
    
    // adjust the byte indices. (They may be behind the data, where there are no others)
    OXTRange t_bytes = chunk_range(t_cu_range . offset + t_first, t_chunk_count);
    x_mark . start = t_bytes . offset;
    x_mark . finish = t_bytes . offset + t_bytes . length;
}

void OXTStringsMarkBytesOfTextByOrdinal(OXTExecContext& ctxt, Chunk_term p_ordinal_type, OXTMarkedText& x_mark)
{
    // The incoming indices are for codeunits
    OXTRange t_cu_range;
    t_cu_range = OXTRangeMakeMinMax(x_mark . start, x_mark . finish);
    
    if (!OXTStringsMakeMarkData(ctxt, x_mark))
        return;
    
    uinteger_t t_first = 0, t_chunk_count = 0;
    OXTStringsGetExtentsByOrdinalInRange(ctxt, CT_BYTE, p_ordinal_type, x_mark . text, &t_cu_range, t_first, t_chunk_count);
    
    // adjust the byte indices
    x_mark . start = t_cu_range . offset + t_first;
    x_mark . finish = x_mark . start + t_chunk_count;
}

////////////////////////////////////////////////////////////////////////////////

OXTTextChunkIterator_Tokenized::OXTTextChunkIterator_Tokenized(OXTStringRef p_text, OXTChunkType p_chunk_type) : OXTTextChunkIterator(p_text, p_chunk_type)
{
    m_sp = new (nothrow) OXTScriptPoint(p_text);
}

OXTTextChunkIterator_Tokenized::OXTTextChunkIterator_Tokenized(OXTStringRef p_text, OXTChunkType p_chunk_type, OXTRange p_restriction) : OXTTextChunkIterator(p_text, p_chunk_type, p_restriction)
{
    // (OXT-Beyond: without memory for its own text it has no script point, see HasText)
    m_sp = nil;
    OXTAutoStringRef t_substring;
    if (!OXTStringCopySubstring(m_text, p_restriction, &t_substring))
        return;
    OXTValueAssign(m_text, *t_substring);
    m_sp = new (nothrow) OXTScriptPoint(m_text);
}

OXTTextChunkIterator_Tokenized::~OXTTextChunkIterator_Tokenized()
{
    delete m_sp;
}

bool OXTTextChunkIterator_Tokenized::Next()
{
    Parse_stat ps;
    {
        OXTErrorsLocked t_locked;
        ps = m_sp -> nexttoken();
    }
    
    bool t_found = true;
    if (ps == PS_ERROR || ps == PS_EOF)
        t_found = false;
    
    if (t_found)
    {
        m_range . offset = m_sp -> getindex();
        m_range . length = OXTStringGetLength(m_sp -> gettoken_stringref());
    }
    
    return t_found;
}

////////////////////////////////////////////////////////////////////////////////

OXTChunkType OXTChunkTypeFromChunkTerm(Chunk_term p_chunk_term)
{
    switch (p_chunk_term)
    {
        case CT_LINE:
            return kOXTChunkTypeLine;
        case CT_PARAGRAPH:
            return kOXTChunkTypeParagraph;
        case CT_SENTENCE:
            return kOXTChunkTypeSentence;
        case CT_ITEM:
            return kOXTChunkTypeItem;
        case CT_TRUEWORD:
            return kOXTChunkTypeTrueWord;
        case CT_WORD:
            return kOXTChunkTypeWord;
        case CT_TOKEN:
            return kOXTChunkTypeToken;
        case CT_CHARACTER:
            return kOXTChunkTypeCharacter;
        case CT_CODEPOINT:
            return kOXTChunkTypeCodepoint;
        case CT_CODEUNIT:
            return kOXTChunkTypeCodeunit;
        case CT_BYTE:
            return kOXTChunkTypeByte;
        default:
            OXTUnreachableReturn(kOXTChunkTypeLine);
    }
}

// (OXT-Beyond: what made an iterator gives nil if there was no memory for it, and has told the script)
static OXTTextChunkIterator *OXTStringsTextChunkIteratorCheck(OXTExecContext& ctxt, OXTTextChunkIterator *p_iterator)
{
    if (p_iterator == nil)
        ctxt . Throw();
    return p_iterator;
}

static OXTTextChunkIterator *OXTStringsTokenIteratorCheck(OXTExecContext& ctxt, OXTTextChunkIterator_Tokenized *p_iterator)
{
    if (p_iterator != nil && !p_iterator -> HasText())
    {
        delete p_iterator;
        p_iterator = nil;
    }
    return OXTStringsTextChunkIteratorCheck(ctxt, p_iterator);
}

OXTTextChunkIterator *OXTStringsTextChunkIteratorCreate(OXTExecContext& ctxt, OXTStringRef p_text, Chunk_term p_chunk_type)
{
    if (p_chunk_type == CT_TOKEN)
    {
        return OXTStringsTokenIteratorCheck(ctxt, new (nothrow) OXTTextChunkIterator_Tokenized(p_text, OXTChunkTypeFromChunkTerm(p_chunk_type)));
    }
    
    return OXTStringsTextChunkIteratorCheck(ctxt, OXTChunkCreateTextChunkIterator(p_text, nil, OXTChunkTypeFromChunkTerm(p_chunk_type), ctxt . GetLineDelimiter(), ctxt . GetItemDelimiter(), ctxt . GetStringComparisonType()));
}

OXTTextChunkIterator *OXTStringsTextChunkIteratorCreateWithRange(OXTExecContext& ctxt, OXTStringRef p_text, OXTRange p_range, Chunk_term p_chunk_type)
{
    if (p_chunk_type == CT_TOKEN)
    {
        return OXTStringsTokenIteratorCheck(ctxt, new (nothrow) OXTTextChunkIterator_Tokenized(p_text, OXTChunkTypeFromChunkTerm(p_chunk_type), p_range));
    }
    
    return OXTStringsTextChunkIteratorCheck(ctxt, OXTChunkCreateTextChunkIterator(p_text, &p_range, OXTChunkTypeFromChunkTerm(p_chunk_type), ctxt . GetLineDelimiter(), ctxt . GetItemDelimiter(), ctxt . GetStringComparisonType()));
}

bool OXTStringsTextChunkIteratorNext(OXTExecContext& ctxt, OXTTextChunkIterator *tci)
{
    tci -> SetOptions(ctxt . GetStringComparisonType());
    
    OXTChunkType t_type;
    t_type = tci -> GetType();
    
    if (t_type == kOXTChunkTypeLine || t_type == kOXTChunkTypeItem)
    {
        OXTStringRef t_delimiter;
        t_delimiter = t_type == kOXTChunkTypeLine ? ctxt . GetLineDelimiter() : ctxt . GetItemDelimiter();
        reinterpret_cast<OXTTextChunkIterator_Delimited *>(tci) -> SetDelimiter(t_delimiter);
    }
    
    return tci -> Next();
}

////////////////////////////////////////////////////////////////////////////////
