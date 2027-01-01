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
   Seth Morrow (2026) and Stam Kapetanakis (2026); its Git history and
   CHANGELOG.md say what changed. */

#include <foundation.h>
#include <foundation-locale.h>
#include <foundation-unicode.h>

#include "foundation-chunk.h"
#include "foundation-private.h"

////////////////////////////////////////////////////////////////////////////////

// How many of p_length there are in a range, which may begin behind them: a part that
// a script names need not be there ("byte -1 of item 10 of x").
static uinteger_t __OXTChunkCountInRange(uinteger_t p_length, const OXTRange *p_range)
{
    if (p_range == nil)
        return p_length;
    
    if (p_range -> offset >= p_length)
        return 0;
    
    return OXTMin(p_range -> length, p_length - p_range -> offset);
}

uinteger_t OXTChunkCountByteChunkCallback(void *context, OXTRange *p_range)
{
    return __OXTChunkCountInRange(OXTDataGetLength(*(OXTDataRef *)context), p_range);
}

uinteger_t OXTChunkCountCodeunitChunkCallback(void *context, OXTRange *p_range)
{
    return __OXTChunkCountInRange(OXTStringGetLength(*(OXTStringRef *)context), p_range);
}

uinteger_t OXTChunkCountGraphemeChunkCallback(void *context, OXTRange *p_range)
{
    OXTRange t_range;
    if (p_range == nil)
        t_range = OXTRangeMake(0, OXTStringGetLength(*(OXTStringRef *)context));
    else
        t_range = *p_range;
    
    OXTRange t_grapheme_range;
    OXTStringUnmapGraphemeIndices(*(OXTStringRef *)context, t_range, t_grapheme_range);
    return t_grapheme_range . length;
}

uinteger_t OXTChunkCountElementChunkCallback(void *context, OXTRange *p_range)
{
    return __OXTChunkCountInRange(OXTProperListGetLength(*(OXTProperListRef *)context), p_range);
}

////////////////////////////////////////////////////////////////////////////////

// AL-2015-02-10: [[ Bug 14532 ]] Allow chunk extents to be counted in a
// given range, to prevent substring copying in text chunk resolution.

// Note the returned r_first and r_chunk count *are* allowed to overrun
// the given range - OXTStringsMarkTextChunkInRange does the work of
// ensuring the absolute indices are restricted accordingly.
bool OXTChunkGetExtentsByRangeInRange(bool p_strict, bool p_boundary_start, bool p_boundary_end, integer_t p_first_index, integer_t p_last_index, OXTChunkCountCallback p_callback, void *p_context, OXTRange *p_range, uindex_t& r_first, uindex_t& r_chunk_count)
{
    // (OXT-Beyond: in 64 bits, as the difference of two indices needs 33)
    int64_t p_first = p_first_index;
    int64_t p_last = p_last_index;
    int64_t t_chunk_count;

    /* Helper closure for making sure that the chunk counting callback
     * is called exactly once. */
    int64_t t_count = 0;
    bool t_counted = false;
    auto t_get_count = [&] {
        if (!t_counted)
        {
            t_count = p_callback(p_context, p_range);
            t_counted = true;
        }
        return t_count;
    };

    // If the first index is negative, count chunks and adjust accordingly.
    // Resolved index should be the index *before* the target first chunk.
    if (p_first < 0)
    {
        p_first += t_get_count();
    }
    else
        p_first--;
    
    // If the last index is negative, count chunks and adjust accordingly.
    // Resolved index should be the index of the target last chunk.
    if (p_last < 0)
    {
        p_last += t_get_count() + 1;
    }
    
    t_chunk_count = p_last - p_first;
    
    if (p_first < 0)
        t_chunk_count += p_first;
    
    if (p_strict)
    {
        // If we counted back too far, the start index is out of range unless we are looking for a start
        // boundary, in which case p_first can be -1 (before the 0-indexed first chunk)
        if (p_first < -1 || (!p_boundary_start && p_first == -1))
            return false;
        
        // If there are no chunks in this range, the range was invalid
        if (t_chunk_count == 0)
            return false;
        
        // If the range extends beyond the number of chunks, the end index is out of range unless we are
        // looking for an end boundary, in which case it can exceed the end index by 1.
        if (p_first + t_chunk_count > t_get_count() + 1 ||
            (!p_boundary_end && p_first + t_chunk_count == t_get_count() + 1))
            return false;
    }
    
    if (p_first < 0)
        p_first = 0;
    
    if (t_chunk_count < 0)
        t_chunk_count = 0;
    
    r_chunk_count = (uindex_t)t_chunk_count;
    r_first = (uindex_t)p_first;
    return true;
}

// AL-2015-03-03: Add booleans to allow chunk ranges to be out of range by 1 in strict mode.
//  This is so that executing things like 'the offset of x after 0 in x' doesn't throw an error.
bool OXTChunkGetExtentsByExpressionInRange(bool p_strict, bool p_boundary_start, bool p_boundary_end, integer_t p_index, OXTChunkCountCallback p_callback, void *p_context, OXTRange *p_range, uindex_t& r_first, uindex_t& r_chunk_count)
{
    // (OXT-Beyond: in 64 bits, as there may be more of them than an integer_t counts)
    int64_t p_first = p_index;
    int64_t t_chunk_count;
    t_chunk_count = 1;
    
    int64_t t_count = 0;
    bool t_counted;
    t_counted = false;
    
    // (OXT-Beyond: in a range, those counted from the start were taken as counted
    // from the end, too)
    if (p_first < 0)
    {
        t_count = p_callback(p_context, p_range);
        t_counted = true;
        p_first += t_count;
    }
    else
        p_first--;
    
    if (p_strict)
    {
        // If we counted back too far, the start index is out of range unless we are looking for a start
        // boundary, in which case p_first can be -1 (before the 0-indexed first chunk)
        if (p_first < -1 || (!p_boundary_start && p_first == -1))
            return false;
        
        if (!t_counted)
            t_count = p_callback(p_context, p_range);
        
        // If the range extends beyond the number of chunks, the end index is out of range unless we are
        // looking for an end boundary, in which case it can exceed the end index by 1.
        if (p_first + t_chunk_count > t_count + 1 || (!p_boundary_end && p_first + t_chunk_count == t_count + 1))
            return false;
    }
    
    if (p_first < 0)
    {
        t_chunk_count = 0;
        p_first = 0;
    }
    
    r_first = (uindex_t)p_first;
    r_chunk_count = (uindex_t)t_chunk_count;
    return true;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTChunkGetExtentsOfByteChunkByRangeInRange(OXTDataRef p_data, OXTRange *p_range, integer_t p_first, integer_t p_last, bool p_strict, bool p_boundary_start, bool p_boundary_end, uindex_t& r_first, uindex_t& r_chunk_count)
{
    return OXTChunkGetExtentsByRangeInRange(p_strict, p_boundary_start, p_boundary_end, p_first, p_last, OXTChunkCountByteChunkCallback, &p_data, p_range, r_first, r_chunk_count);
}

bool OXTChunkGetExtentsOfByteChunkByExpressionInRange(OXTDataRef p_data, OXTRange *p_range, integer_t p_first, bool p_strict, bool p_boundary_start, bool p_boundary_end, uindex_t& r_first, uindex_t& r_chunk_count)
{
    return OXTChunkGetExtentsByExpressionInRange(p_strict, p_boundary_start, p_boundary_end, p_first, OXTChunkCountByteChunkCallback, &p_data, p_range, r_first, r_chunk_count);
}

bool OXTChunkGetExtentsOfCodeunitChunkByRangeInRange(OXTStringRef p_string, OXTRange *p_range, integer_t p_first, integer_t p_last, bool p_strict, bool p_boundary_start, bool p_boundary_end, uindex_t& r_first, uindex_t& r_chunk_count)
{
    return OXTChunkGetExtentsByRangeInRange(p_strict, p_boundary_start, p_boundary_end, p_first, p_last, OXTChunkCountCodeunitChunkCallback, &p_string, p_range, r_first, r_chunk_count);
}

bool OXTChunkGetExtentsOfCodeunitChunkByExpressionInRange(OXTStringRef p_string, OXTRange *p_range, integer_t p_first, bool p_strict, bool p_boundary_start, bool p_boundary_end, uindex_t& r_first, uindex_t& r_chunk_count)
{
    return OXTChunkGetExtentsByExpressionInRange(p_strict, p_boundary_start, p_boundary_end, p_first, OXTChunkCountCodeunitChunkCallback, &p_string, p_range, r_first, r_chunk_count);
}

bool OXTChunkGetExtentsOfGraphemeChunkByRangeInRange(OXTStringRef p_string, OXTRange *p_range, integer_t p_first, integer_t p_last, bool p_strict, bool p_boundary_start, bool p_boundary_end, uindex_t& r_first, uindex_t& r_chunk_count)
{
    return OXTChunkGetExtentsByRangeInRange(p_strict, p_boundary_start, p_boundary_end, p_first, p_last, OXTChunkCountGraphemeChunkCallback, &p_string, p_range, r_first, r_chunk_count);
}

bool OXTChunkGetExtentsOfGraphemeChunkByExpressionInRange(OXTStringRef p_string, OXTRange *p_range, integer_t p_first, bool p_strict, bool p_boundary_start, bool p_boundary_end, uindex_t& r_first, uindex_t& r_chunk_count)
{
    return OXTChunkGetExtentsByExpressionInRange(p_strict, p_boundary_start, p_boundary_end, p_first, OXTChunkCountGraphemeChunkCallback, &p_string, p_range, r_first, r_chunk_count);
}

bool OXTChunkGetExtentsOfElementChunkByRangeInRange(OXTProperListRef p_list, OXTRange *p_range, integer_t p_first, integer_t p_last, bool p_strict, bool p_boundary_start, bool p_boundary_end, uindex_t& r_first, uindex_t& r_chunk_count)
{
    return OXTChunkGetExtentsByRangeInRange(p_strict, p_boundary_start, p_boundary_end, p_first, p_last, OXTChunkCountElementChunkCallback, &p_list, p_range, r_first, r_chunk_count);
}

bool OXTChunkGetExtentsOfElementChunkByExpressionInRange(OXTProperListRef p_list, OXTRange *p_range, integer_t p_first, bool p_strict, bool p_boundary_start, bool p_boundary_end, uindex_t& r_first, uindex_t& r_chunk_count)
{
    return OXTChunkGetExtentsByExpressionInRange(p_strict, p_boundary_start, p_boundary_end, p_first, OXTChunkCountElementChunkCallback, &p_list, p_range, r_first, r_chunk_count);
}

////////////////////////////////////////////////////////////////////////////////

// Finds a chunk that has a delimiter on each side, or the start or the end of the
// string. After one that has none behind it, the search goes on p_gap further.
//
// OXT-Beyond: each place where there was none was one call deeper, so a long text
// with many of them ended the engine: "b" is among the items of 400,000 times
// "abc,".
static bool __OXTChunkFindBetweenDelimiters(OXTStringRef p_string, OXTStringRef p_chunk, OXTStringRef p_delimiter, OXTStringOptions p_options, OXTRange p_range, uindex_t p_gap, OXTRange& r_range)
{
    uindex_t t_length;
    t_length = OXTStringGetLength(p_string);
    
    uindex_t t_from, t_to;
    t_from = OXTMin(p_range . offset, t_length);
    t_to = t_from + OXTMin(p_range . length, t_length - t_from);
    
    OXTRange t_range;
    while (OXTStringFind(p_string, OXTRangeMakeMinMax(t_from, t_to), p_chunk, p_options, &t_range))
    {
        uindex_t t_end, t_shared;
        t_end = t_range . offset + t_range . length;
        
        // if there is no delimiter to the left then continue searching the string.
        if (t_range . offset != 0 &&
            !OXTStringSharedSuffix(p_string, OXTRangeMake(0, t_range . offset), p_delimiter, p_options, t_shared))
            t_from = t_end;
        // if there is no delimiter to the right then continue searching the string.
        else if (t_end != t_length &&
                 !OXTStringSharedPrefix(p_string, OXTRangeMake(t_end, UINDEX_MAX), p_delimiter, p_options, t_shared))
            t_from = t_end + p_gap;
        else
        {
            r_range = t_range;
            return true;
        }
        
        if (t_from >= t_to)
            break;
    }
    
    return false;
}

bool OXTChunkIsAmongTheChunksOfRange(OXTStringRef p_chunk, OXTStringRef p_string, OXTStringRef p_delimiter, OXTStringOptions p_options, OXTRange p_range)
{
    OXTRange t_range;
    return __OXTChunkFindBetweenDelimiters(p_string, p_chunk, p_delimiter, p_options, p_range, 0, t_range);
}

bool OXTChunkOffsetOfChunkInRange(OXTStringRef p_string, OXTStringRef p_needle, OXTStringRef p_delimiter, bool p_whole_matches, OXTStringOptions p_options, OXTRange p_range, uindex_t& r_offset)
{
    OXTRange t_range;
    // If we are in wholeMatches mode, ensure the delimiter is either side.
    if (p_whole_matches ?
            !__OXTChunkFindBetweenDelimiters(p_string, p_needle, p_delimiter, p_options, p_range, 1, t_range) :
            !OXTStringFind(p_string, p_range, p_needle, p_options, &t_range))
        return false;
    
    r_offset = t_range . offset;
    return true;
}

// Whether a char of the native encoding is whitespace. The ASCII range is the
// same in every native encoding, so it is answered directly; the few other
// chars are mapped to Unicode and tested as the chars of any string are.
static inline bool __OXTChunkNativeCharIsWhitespace(char_t p_char)
{
    if (p_char < 0x80)
        return (p_char >= 0x09 && p_char <= 0x0D) || p_char == 0x20;
    
    return OXTUnicodeIsWhitespace(OXTUnicodeCharMapFromNative(p_char));
}

// Move x_offset on from where it is to the first char which is whitespace
// (if p_to_whitespace is true) or is not whitespace (if it is false), or to
// p_length if there is no such char.
static void __OXTChunkSkipToWhitespaceChange(OXTStringRef p_string, uindex_t p_length, bool p_to_whitespace, uindex_t& x_offset)
{
    // The chars of an immutable native string can be looked at directly.
    if (OXTStringIsNative(p_string) && !OXTStringIsMutable(p_string))
    {
        const char_t *t_chars;
        t_chars = OXTStringGetNativeCharPtr(p_string);
        if (t_chars != nil)
        {
            while (x_offset < p_length &&
                   __OXTChunkNativeCharIsWhitespace(t_chars[x_offset]) != p_to_whitespace)
                x_offset++;
            return;
        }
    }
    
    while (x_offset < p_length &&
           OXTUnicodeIsWhitespace(OXTStringGetCharAtIndex(p_string, x_offset)) != p_to_whitespace)
        x_offset++;
}

void OXTChunkSkipWord(OXTStringRef p_string, OXTStringRef p_line_delimiter, OXTStringOptions p_options, bool p_skip_spaces, uindex_t& x_offset)
{
    uindex_t t_length = OXTStringGetLength(p_string);
    uindex_t t_end_quote_offset = t_length;
    uindex_t t_end_line_offset = t_length;
    
    if (OXTStringGetCharAtIndex(p_string, x_offset) == '"')
    {
        // then bump the offset up to the next quotation mark + 1, or the beginning of the next line
        // if neither of these are present then set offset to string length.
        if (!OXTStringFirstIndexOfChar(p_string, '"', x_offset + 1, kOXTStringOptionCompareExact, t_end_quote_offset))
            t_end_quote_offset = t_length;
        if (!OXTStringFirstIndexOf(p_string, p_line_delimiter, x_offset + 1, p_options, t_end_line_offset))
            t_end_line_offset = t_length;
        
        if (t_end_quote_offset < t_end_line_offset)
            x_offset = t_end_quote_offset + 1;
        else if (t_end_line_offset < t_end_quote_offset)
            x_offset = t_end_line_offset + OXTStringGetLength(p_line_delimiter);
        else
            x_offset = t_length;
    }
    else
    {
        __OXTChunkSkipToWhitespaceChange(p_string, t_length, true, x_offset);
    }
    
    if (p_skip_spaces)
    {
        __OXTChunkSkipToWhitespaceChange(p_string, t_length, false, x_offset);
    }
}

////////////////////////////////////////////////////////////////////////////////

OXTTextChunkIterator::OXTTextChunkIterator(OXTStringRef p_text, OXTChunkType p_chunk_type)
{
    m_text = OXTValueRetain(p_text);
    m_length = OXTStringGetLength(p_text);
    m_chunk_type = p_chunk_type;
    m_range = OXTRangeMake(0, 0);
    // AL-2014-10-24: [[ Bug 13783 ]] Set exhausted to true if the string is immediately exhausted
    m_exhausted = OXTStringIsEmpty(p_text);
    m_options = kOXTStringOptionCompareCaseless;
}

// AL-2015-02-10: [[ Bug 14532 ]] Add text chunk iterator constructor for restricted range chunk operations.
OXTTextChunkIterator::OXTTextChunkIterator(OXTStringRef p_text, OXTChunkType p_chunk_type, OXTRange p_restriction)
{
    m_text = OXTValueRetain(p_text);
    m_length = p_restriction . length == UINDEX_MAX ? OXTStringGetLength(m_text) : p_restriction . offset + p_restriction . length;
    m_chunk_type = p_chunk_type;
    m_range = OXTRangeMake(p_restriction . offset, 0);
    // AL-2014-10-24: [[ Bug 13783 ]] Set exhausted to true if the string is immediately exhausted
    m_exhausted = (p_restriction . length == 0 || p_restriction . offset>= OXTStringGetLength(m_text));
    m_options = kOXTStringOptionCompareCaseless;
}

OXTTextChunkIterator::~OXTTextChunkIterator()
{
    OXTValueRelease(m_text);
}

////////////////////////////////////////////////////////////////////////////////

OXTTextChunkIterator_Grapheme::OXTTextChunkIterator_Grapheme(OXTStringRef p_text, OXTChunkType p_chunk_type) : OXTTextChunkIterator(p_text, p_chunk_type)
{
    ;
}

OXTTextChunkIterator_Grapheme::OXTTextChunkIterator_Grapheme(OXTStringRef p_text, OXTChunkType p_chunk_type, OXTRange p_restriction) : OXTTextChunkIterator(p_text, p_chunk_type, p_restriction)
{
    ;
}

OXTTextChunkIterator_Grapheme::~OXTTextChunkIterator_Grapheme()
{
    ;
}

bool OXTTextChunkIterator_Grapheme::Next()
{
    m_range . offset = m_range . offset + m_range . length;
    
    if (m_range . offset >= m_length)
        return false;
    
    uindex_t t_next;
    t_next = OXTStringGraphemeBreakIteratorAdvance(m_text, m_range . offset);
    
    if (t_next == kOXTLocaleBreakIteratorDone)
    {
        m_exhausted = true;
        t_next = m_length;
    }
    
    m_range . length = t_next - m_range . offset;
    return true;
}

bool OXTTextChunkIterator_Grapheme::IsAmong(OXTStringRef p_needle)
{
    if (OXTStringIsEmpty(p_needle))
        return false;
    
    while (Next())
        if (OXTStringSubstringIsEqualTo(m_text, m_range, p_needle, m_options))
            return true;
    
    return false;
}

////////////////////////////////////////////////////////////////////////////////

OXTTextChunkIterator_Codepoint::OXTTextChunkIterator_Codepoint(OXTStringRef p_text, OXTChunkType p_chunk_type) : OXTTextChunkIterator(p_text, p_chunk_type)
{
    ;
}

OXTTextChunkIterator_Codepoint::OXTTextChunkIterator_Codepoint(OXTStringRef p_text, OXTChunkType p_chunk_type, OXTRange p_restriction) : OXTTextChunkIterator(p_text, p_chunk_type, p_restriction)
{
    ;
}

OXTTextChunkIterator_Codepoint::~OXTTextChunkIterator_Codepoint()
{
    ;
}

bool OXTTextChunkIterator_Codepoint::Next()
{
    m_range . offset = m_range . offset + m_range . length;
    
    if (m_range . offset >= m_length)
        return false;
    
    if (OXTStringIsValidSurrogatePair(m_text, m_range . offset))
        m_range . length = 2;
    else
        m_range . length = 1;
    
    if (m_range . offset + m_range . length == m_length)
        m_exhausted = true;
    
    return true;
}

bool OXTTextChunkIterator_Codepoint::IsAmong(OXTStringRef p_needle)
{
    if (OXTStringIsEmpty(p_needle))
        return false;
    
    while (Next())
        if (OXTStringSubstringIsEqualTo(m_text, m_range, p_needle, m_options))
            return true;
    
    return false;
}

////////////////////////////////////////////////////////////////////////////////

OXTTextChunkIterator_Codeunit::OXTTextChunkIterator_Codeunit(OXTStringRef p_text, OXTChunkType p_chunk_type) : OXTTextChunkIterator(p_text, p_chunk_type)
{
    ;
}

OXTTextChunkIterator_Codeunit::OXTTextChunkIterator_Codeunit(OXTStringRef p_text, OXTChunkType p_chunk_type, OXTRange p_restriction) : OXTTextChunkIterator(p_text, p_chunk_type, p_restriction)
{
    ;
}

OXTTextChunkIterator_Codeunit::~OXTTextChunkIterator_Codeunit()
{
    ;
}

bool OXTTextChunkIterator_Codeunit::Next()
{
    m_range . offset = m_range . offset + m_range . length;
    if (m_range . offset == m_length - 1)
        m_exhausted = true;
    else if (m_range . offset >= m_length)
        return false;
    
    m_range . length = 1;
    return true;
}

bool OXTTextChunkIterator_Codeunit::IsAmong(OXTStringRef p_needle)
{
    if (OXTStringIsEmpty(p_needle))
        return false;
    
    return OXTStringFind(m_text, OXTRangeMake(0, m_length), p_needle, m_options, nil);
}

uindex_t OXTTextChunkIterator_Codeunit::ChunkOffset(OXTStringRef p_needle, uindex_t p_start_offset, uindex_t *p_end_offset, bool p_whole_matches)
{
    // AL-2015-07-20: [[ Bug 15618 ]] Search for the codeunit within the specified range
    OXTRange t_in_range;
    t_in_range = OXTRangeMake(p_start_offset, p_end_offset != nil ? *p_end_offset : m_length);
    
    OXTRange t_range;
    if (OXTStringFind(m_text, t_in_range, p_needle, m_options, &t_range))
    {
        if (!p_whole_matches || t_range . length == 1)
            return t_range . offset + 1;
    }
    
    return 0;
}

uindex_t OXTTextChunkIterator_Codeunit::CountChunks()
{
    return m_length;
}

////////////////////////////////////////////////////////////////////////////////

OXTTextChunkIterator_Delimited::OXTTextChunkIterator_Delimited(OXTStringRef p_text, OXTChunkType p_chunk_type, OXTStringRef p_delimiter) : OXTTextChunkIterator(p_text, p_chunk_type)
{
    m_delimiter = OXTValueRetain(p_delimiter);
    m_delimiter_length = OXTStringGetLength(p_delimiter);
    m_first_chunk = true;
}

OXTTextChunkIterator_Delimited::OXTTextChunkIterator_Delimited(OXTStringRef p_text, OXTChunkType p_chunk_type, OXTStringRef p_delimiter, OXTRange p_restriction) : OXTTextChunkIterator(p_text, p_chunk_type, p_restriction)
{
    m_delimiter = OXTValueRetain(p_delimiter);
    m_delimiter_length = OXTStringGetLength(p_delimiter);
    m_first_chunk = true;
}

OXTTextChunkIterator_Delimited::~OXTTextChunkIterator_Delimited()
{
    OXTValueRelease(m_delimiter);
}

bool OXTTextChunkIterator_Delimited::Next()
{
    uindex_t t_offset = m_range . offset + m_range . length;
    
    if (!m_first_chunk)
        t_offset += m_delimiter_length;
    
    if (t_offset >= m_length)
        return false;
    
    m_range . offset = t_offset;
    m_first_chunk = false;
            
    OXTRange t_found_range;
    // calculate the length of the line / item
    // AL-2015-02-10: [[ Bug 14532 ]] Use restricted range for delimiter search
    if (!OXTStringFind(m_text, OXTRangeMakeMinMax(t_offset, m_length), m_delimiter, m_options, &t_found_range))
    {
        m_range . length = m_length - m_range . offset;
        m_exhausted = true;
    }
    else
    {
        m_range . length = t_found_range . offset - m_range . offset;
        // AL-2014-10-15: [[ Bug 13671 ]] Keep track of matched delimiter length to increment offset correctly
        m_delimiter_length = t_found_range . length;
        
        if (t_found_range . offset + t_found_range . length == m_length)
            m_exhausted = true;
    }

    return true;
}

bool OXTTextChunkIterator_Delimited::IsAmong(OXTStringRef p_needle)
{
    // if the pattern is empty, we use the default behavior -
    // i.e. go through chunk by chunk to find an empty one.
    if (!OXTStringIsEmpty(p_needle))
    {
        // Otherwise we need to find p_needle and check to see if there is a delimiter either side.
        // This is because of the case where the delimiter is within p_needle - e.g.
        // "a,b" is among the items of "a,b,c,d" should return true.
        return OXTChunkIsAmongTheChunksOfRange(p_needle, m_text, m_delimiter, m_options, OXTRangeMakeMinMax(m_range . offset, m_length));
    }
    
    while (Next())
        if (OXTStringSubstringIsEqualTo(m_text, m_range, p_needle, m_options))
            return true;
    
    // AL-2014-09-10: [[ Bug 13356 ]] If we were not 'exhausted', then there was a trailing delimiter
    //  which means empty is considered to be among the chunks.
    if (OXTStringIsEmpty(p_needle) && !m_exhausted)
        return true;
    
    return false;
}

uindex_t OXTTextChunkIterator_Delimited::ChunkOffset(OXTStringRef p_needle, uindex_t p_start_offset, uindex_t *p_end_offset, bool p_whole_matches)
{
    // Ensure that when no item is skipped, the offset starts from the first item - without skipping it
    uindex_t t_chunk_offset;
    t_chunk_offset = 1;
    
    // Skip ahead to the first (1-indexed) chunk of interest.
    p_start_offset += 1;
    while (p_start_offset)
    {
        if (!Next())
            break;
        p_start_offset--;
    }
    
    // If we skip past the last chunk, we are done.
    if (p_start_offset > 0)
        return 0;
    
    // MW-2013-01-21: item/line/paragraph offset do not currently operate on a 'split' basis.
    //   Instead, they return the index of the chunk in which p_chunk starts and if
    //   wholeMatches is true, then before and after the found range must be the del
    //   or eos. e.g.
    //     itemOffset("a,b", "aa,b,cc") => 1 if wholeMatches false, 0 otherwise
    //     itemOffset("b,c", "a,b,c") => 2
    
    // If we're looking for empty, then we have to iterate through the chunks.
    if (!OXTStringIsEmpty(p_needle))
    {
        uindex_t t_found_offset;
        if (!OXTChunkOffsetOfChunkInRange(m_text, p_needle, m_delimiter, p_whole_matches, m_options, OXTRangeMakeMinMax(m_range . offset, m_length), t_found_offset))
            return 0;
        
        // Count the number of delimiters between the start of the first chunk
        // and the start of the found string.
        t_chunk_offset += OXTStringCount(m_text, OXTRangeMakeMinMax(m_range . offset, t_found_offset), m_delimiter, m_options);
        
        // AL-2015-07-20: [[ Bug 15618 ]] If the chunk found is outside the specified range, return 0 (not found)
        if (p_end_offset != nil && t_chunk_offset > *p_end_offset)
            return 0;
        
        return t_chunk_offset;
    }
    
    // Otherwise, just iterate through the chunks.
    do
    {
        // AL-2015-07-20: [[ Bug 15618 ]] If there is an end offset, don't exceed it.
        if (p_end_offset != nil && t_chunk_offset > *p_end_offset)
            break;
        
        if (p_whole_matches)
        {
            if (OXTStringSubstringIsEqualTo(m_text, OXTRangeMakeMinMax(m_range . offset, m_length), p_needle, m_options))
                return t_chunk_offset;
        }
        else
        {
            if (OXTStringSubstringContains(m_text, OXTRangeMakeMinMax(m_range . offset, m_length), p_needle, m_options))
                return t_chunk_offset;
        }
        t_chunk_offset++;
    }
    while (Next());
    
    // if not found then return 0.
    return 0;

}

////////////////////////////////////////////////////////////////////////////////

OXTTextChunkIterator_ICU::OXTTextChunkIterator_ICU(OXTStringRef p_text, OXTChunkType p_chunk_type) : OXTTextChunkIterator(p_text, p_chunk_type)
{
    m_break_position = 0;
    OXTBreakIteratorRef break_iterator;
    break_iterator = nil;
    
    switch (p_chunk_type)
    {
        case kOXTChunkTypeSentence:
        {
            OXTRange t_range;
            uindex_t t_end;
            /* UNCHECKED */ OXTLocaleBreakIteratorCreate(kOXTLocaleBasic, kOXTBreakIteratorTypeSentence, break_iterator);
            /* UNCHECKED */ OXTLocaleBreakIteratorSetText(break_iterator, m_text);
            t_range . length = 0;
            t_range . offset = 0;
            
            while ((t_end = OXTLocaleBreakIteratorAdvance(break_iterator)) != kOXTLocaleBreakIteratorDone)
            {
                t_range . offset += t_range . length;
                t_range . length = t_end - t_range . offset;
                m_breaks . Push(t_range);
            }
        }
            break;
        case kOXTChunkTypeTrueWord:
        {
            OXTAutoArray<uindex_t> t_breaks;
            /* UNCHECKED */ OXTLocaleBreakIteratorCreate(kOXTLocaleBasic, kOXTBreakIteratorTypeWord, break_iterator);
            /* UNCHECKED */ OXTLocaleBreakIteratorSetText(break_iterator, m_text);
            OXTRange t_range = OXTRangeMake(0, 0);
            
            while (OXTLocaleWordBreakIteratorAdvance(m_text, break_iterator, t_range)
                   && t_range . offset + t_range . length != kOXTLocaleBreakIteratorDone)
            {
                m_breaks . Push(t_range);
            }
        }
            break;
        default:
            OXTUnreachable();
    }
    
    if (break_iterator != nil)
        OXTLocaleBreakIteratorRelease(break_iterator);
}

OXTTextChunkIterator_ICU::OXTTextChunkIterator_ICU(OXTStringRef p_text, OXTChunkType p_chunk_type, OXTRange p_restriction) : OXTTextChunkIterator(p_text, p_chunk_type, p_restriction)
{
    m_break_position = 0;
    OXTBreakIteratorRef break_iterator;
    break_iterator = nil;
    
    switch (p_chunk_type)
    {
        case kOXTChunkTypeSentence:
        {
            OXTAutoStringRef t_substring;
            OXTStringCopySubstring(m_text, p_restriction, &t_substring);
            OXTRange t_range;
            uindex_t t_end;
            /* UNCHECKED */ OXTLocaleBreakIteratorCreate(kOXTLocaleBasic, kOXTBreakIteratorTypeSentence, break_iterator);
            /* UNCHECKED */ OXTLocaleBreakIteratorSetText(break_iterator, *t_substring);
            // PM-2015-05-26: [[ Bug 15422 ]] Start with zero length to make sure the first trueWord is counted
            t_range . length = 0;
            t_range . offset = 0;
            
            // (OXT-Beyond: where a sentence ends counts from the start of the
            // substring, too)
            while ((t_end = OXTLocaleBreakIteratorAdvance(break_iterator)) != kOXTLocaleBreakIteratorDone)
            {
                t_range . offset += t_range . length;
                t_range . length = t_end - t_range . offset;
                m_breaks . Push(OXTRangeMake(t_range . offset + p_restriction . offset,
                                            t_range . length));
            }
        }
            break;
        case kOXTChunkTypeTrueWord:
        {
            OXTAutoStringRef t_substring;
            OXTStringCopySubstring(m_text, p_restriction, &t_substring);
            OXTAutoArray<uindex_t> t_breaks;
            /* UNCHECKED */ OXTLocaleBreakIteratorCreate(kOXTLocaleBasic, kOXTBreakIteratorTypeWord, break_iterator);
            /* UNCHECKED */ OXTLocaleBreakIteratorSetText(break_iterator, *t_substring);
            OXTRange t_rel_range;
            t_rel_range = OXTRangeMake(0, 0);

            while (OXTLocaleWordBreakIteratorAdvance(*t_substring, break_iterator, t_rel_range)
                   && t_rel_range . offset + t_rel_range . length != kOXTLocaleBreakIteratorDone)
            {
                m_breaks . Push(OXTRangeMake(t_rel_range . offset + p_restriction . offset,
                                            t_rel_range . length));
            }
        }
        break;
        default:
            OXTUnreachable();
    }
    
    if (break_iterator != nil)
        OXTLocaleBreakIteratorRelease(break_iterator);
    
}
OXTTextChunkIterator_ICU::~OXTTextChunkIterator_ICU()
{

}

bool OXTTextChunkIterator_ICU::Next()
{
    // We have a word, sentence or character delimiter, we just have to get the range stored from the constructor
    if (m_break_position < m_breaks . Size())
    {
        m_range = m_breaks[m_break_position++];
        
        if (m_break_position == m_breaks . Size())
            m_exhausted = true;
        
        return true;
    }
    
    return false;
}

////////////////////////////////////////////////////////////////////////////////

OXTTextChunkIterator_Word::OXTTextChunkIterator_Word(OXTStringRef p_text, OXTChunkType p_chunk_type, OXTStringRef p_line_delimiter) : OXTTextChunkIterator(p_text, p_chunk_type)
{
    m_line_delimiter = OXTValueRetain(p_line_delimiter);
}

OXTTextChunkIterator_Word::OXTTextChunkIterator_Word(OXTStringRef p_text, OXTChunkType p_chunk_type, OXTStringRef p_line_delimiter, OXTRange p_range) : OXTTextChunkIterator(p_text, p_chunk_type, p_range)
{
    m_line_delimiter = OXTValueRetain(p_line_delimiter);
}

OXTTextChunkIterator_Word::~OXTTextChunkIterator_Word()
{
    OXTValueRelease(m_line_delimiter);
}

bool OXTTextChunkIterator_Word::Next()
{
    uindex_t t_offset = m_range . offset + m_range . length;
    
    if (t_offset >= m_length)
        return false;
    
    m_range . offset = t_offset;
    
    // if there are consecutive spaces at the beginning, skip them
    __OXTChunkSkipToWhitespaceChange(m_text, m_length, false, t_offset);
    
    if (t_offset >= m_length)
        return false;
    
    m_range . offset = t_offset;
    
    OXTChunkSkipWord(m_text, m_line_delimiter, m_options, false, t_offset);
    
    // AL-2015-02-10: [[ Bug 14532 ]] Use restricted range for exhaustion check
    // (OXT-Beyond: and a word goes no further than the range)
    if (t_offset >= m_length)
    {
        t_offset = m_length;
        m_exhausted = true;
    }
    
    m_range . length = t_offset - m_range . offset;

    return true;
}

////////////////////////////////////////////////////////////////////////////////

OXTTextChunkIterator *OXTChunkCreateTextChunkIterator(OXTStringRef p_text, OXTRange *p_range, OXTChunkType p_chunk_type, OXTStringRef p_line_delimiter, OXTStringRef p_item_delimiter, OXTStringOptions p_options)
{
    p_chunk_type = OXTChunkTypeSimplify(p_text, p_chunk_type);
    
    OXTTextChunkIterator *t_iterator = nil;
    
    switch (p_chunk_type)
    {
        case kOXTChunkTypeSentence:
        case kOXTChunkTypeTrueWord:
            if (p_range != nil)
                t_iterator = new (nothrow) OXTTextChunkIterator_ICU(p_text, p_chunk_type, *p_range);
            else
                t_iterator = new (nothrow) OXTTextChunkIterator_ICU(p_text, p_chunk_type);
            break;
        case kOXTChunkTypeLine:
        case kOXTChunkTypeItem:
            OXTStringRef t_delimiter;
            if (p_chunk_type == kOXTChunkTypeLine)
                t_delimiter = p_line_delimiter;
            else
                t_delimiter = p_item_delimiter;
 
            if (p_range != nil)
                t_iterator = new (nothrow) OXTTextChunkIterator_Delimited(p_text, p_chunk_type, t_delimiter, *p_range);
            else
                t_iterator = new (nothrow) OXTTextChunkIterator_Delimited(p_text, p_chunk_type, t_delimiter);
            break;
            
        case kOXTChunkTypeParagraph:
            if (p_range != nil)
                t_iterator = new (nothrow) OXTTextChunkIterator_Delimited(p_text, p_chunk_type, OXTSTR("\n"), *p_range);
            else
                t_iterator = new (nothrow) OXTTextChunkIterator_Delimited(p_text, p_chunk_type, OXTSTR("\n"));
            break;
            
        case kOXTChunkTypeWord:
            // AL-2015-10-08: [[ Bug 16161 ]] Word chunk needs to be passed line delimiter
            //  as words are also delimited by line breaks.
            if (p_range != nil)
                t_iterator = new (nothrow) OXTTextChunkIterator_Word(p_text, p_chunk_type, p_line_delimiter, *p_range);
            else
                t_iterator = new (nothrow) OXTTextChunkIterator_Word(p_text, p_chunk_type, p_line_delimiter);
            break;
        case kOXTChunkTypeCharacter:
            if (p_range != nil)
                t_iterator = new (nothrow) OXTTextChunkIterator_Grapheme(p_text, p_chunk_type, *p_range);
            else
                t_iterator = new (nothrow) OXTTextChunkIterator_Grapheme(p_text, p_chunk_type);
            break;
        case kOXTChunkTypeCodepoint:
            if (p_range != nil)
                t_iterator = new (nothrow) OXTTextChunkIterator_Codepoint(p_text, p_chunk_type, *p_range);
            else
                t_iterator = new (nothrow) OXTTextChunkIterator_Codepoint(p_text, p_chunk_type);
            break;
        case kOXTChunkTypeCodeunit:
            if (p_range != nil)
                t_iterator = new (nothrow) OXTTextChunkIterator_Codeunit(p_text, p_chunk_type, *p_range);
            else
                t_iterator = new (nothrow) OXTTextChunkIterator_Codeunit(p_text, p_chunk_type);
            break;
        default:
            OXTAssert(false);
    }
    
    t_iterator -> SetOptions(p_options);
    
    return t_iterator;
}

////////////////////////////////////////////////////////////////////////////////

OXTChunkType OXTChunkTypeSimplify(OXTStringRef p_string, OXTChunkType p_type)
{
    switch (p_type)
    {
        case kOXTChunkTypeCharacter:
        case kOXTChunkTypeCodepoint:
            // OXT-Beyond: this has always been true of the strings with native
            // characters only, and has to stay so. The iterators give other answers
            // for a needle of more than one char: "bc" is among the codepoints of
            // "abc", and in Greek letters the same is false.
            if (OXTStringCanBeNative(p_string))
                return kOXTChunkTypeCodeunit;
            break;
        default:
            break;
    }
    
    return p_type;
}
