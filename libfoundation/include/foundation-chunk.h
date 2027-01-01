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

#ifndef __OXT_FOUNDATION_CHUNK__
#define __OXT_FOUNDATION_CHUNK__

#ifndef __OXT_FOUNDATION_AUTO__
#include "foundation-auto.h"
#endif

enum OXTChunkType
{
    kOXTChunkTypeLine,
    kOXTChunkTypeParagraph,
    kOXTChunkTypeSentence,
    kOXTChunkTypeItem,
    kOXTChunkTypeTrueWord,
    kOXTChunkTypeWord,
    kOXTChunkTypeToken,
    kOXTChunkTypeCharacter,
    kOXTChunkTypeCodepoint,
    kOXTChunkTypeCodeunit,
    kOXTChunkTypeByte,
};

// OXT-Beyond: a place in a text is an integer of 64 bits, as a text can have more characters than
// one of 32 bits counts with a sign, and as a script names places that are not there ("char 1 to
// 5000000000 of tText"). No text goes as far as this, from its start or from its end; and what is
// worked out with such places always fits.
const int64_t kOXTChunkFarthestPlace = (int64_t)1 << 48;

typedef uinteger_t (OXTChunkCountCallback(void *context, OXTRange *range));

uinteger_t OXTChunkCountByteChunkCallback(void *context, OXTRange *range);
uinteger_t OXTChunkCountCodeunitChunkCallback(void *context, OXTRange *range);

uindex_t OXTChunkCountChunkChunksInRange(OXTStringRef p_string, OXTStringRef p_delimiter, OXTStringOptions p_options, OXTRange *p_range);

// The parts of a text or of data from one to another ("item 2 to 4", "byte -3 to -1"), as how many
// there are before the first, and how many they are. Where they need not be there (p_strict is
// false) the numbers are as large as what was asked for, which may be more than a text has room for.
// No place may be further away than kOXTChunkFarthestPlace.
bool OXTChunkGetExtentsByRangeInRange(bool p_strict, bool p_boundary_start, bool p_boundary_end, int64_t p_first, int64_t p_last, OXTChunkCountCallback p_callback, void *p_context, OXTRange *p_range, int64_t& r_first, int64_t& r_chunk_count);
bool OXTChunkGetExtentsByExpressionInRange(bool p_strict, bool p_boundary_start, bool p_boundary_end, integer_t p_first, OXTChunkCountCallback p_callback, void *p_context, OXTRange *p_range, uindex_t& r_first, uindex_t& r_chunk_count);

bool OXTChunkGetExtentsOfByteChunkByRangeInRange(OXTDataRef p_data, OXTRange *p_range, integer_t p_first, integer_t p_last, bool p_strict, bool p_boundary_start, bool p_boundary_end, uindex_t& r_first, uindex_t& r_chunk_count);

bool OXTChunkGetExtentsOfByteChunkByExpressionInRange(OXTDataRef p_data, OXTRange *p_range, integer_t p_first, bool p_strict, bool p_boundary_start, bool p_boundary_end, uindex_t& r_first, uindex_t& r_chunk_count);

bool OXTChunkGetExtentsOfCodeunitChunkByRangeInRange(OXTStringRef p_data, OXTRange *p_range, integer_t p_first, integer_t p_last, bool p_strict, bool p_boundary_start, bool p_boundary_end, uindex_t& r_first, uindex_t& r_chunk_count);
bool OXTChunkGetExtentsOfCodeunitChunkByExpressionInRange(OXTStringRef p_data, OXTRange *p_range, integer_t p_first, bool p_strict, bool p_boundary_start, bool p_boundary_end, uindex_t& r_first, uindex_t& r_chunk_count);

bool OXTChunkGetExtentsOfGraphemeChunkByRangeInRange(OXTStringRef p_string, OXTRange *p_range, integer_t p_first, integer_t p_last, bool p_strict, bool p_boundary_start, bool p_boundary_end, uindex_t& r_first, uindex_t& r_chunk_count);
bool OXTChunkGetExtentsOfGraphemeChunkByExpressionInRange(OXTStringRef p_string, OXTRange *p_range, integer_t p_first, bool p_strict, bool p_boundary_start, bool p_boundary_end, uindex_t& r_first, uindex_t& r_chunk_count);

bool OXTChunkGetExtentsOfElementChunkByRangeInRange(OXTProperListRef p_string, OXTRange *p_range, integer_t p_first, integer_t p_last, bool p_strict, bool p_boundary_start, bool p_boundary_end, uindex_t& r_first, uindex_t& r_chunk_count);
bool OXTChunkGetExtentsOfElementChunkByExpressionInRange(OXTProperListRef p_string, OXTRange *p_range, integer_t p_first, bool p_strict, bool p_boundary_start, bool p_boundary_end, uindex_t& r_first, uindex_t& r_chunk_count);

bool OXTChunkGetExtentsOfChunkChunkByRangeInRange(OXTStringRef p_string, OXTRange *p_range, OXTStringRef p_delimiter, OXTStringOptions p_options, integer_t p_first, integer_t p_last, bool p_strict, bool p_boundary_start, bool p_boundary_end, uindex_t& r_first, uindex_t& r_chunk_count);
bool OXTChunkGetExtentsOfChunkChunkByExpressionInRange(OXTStringRef p_string, OXTRange *p_range, OXTStringRef p_delimiter, OXTStringOptions p_options, integer_t p_first, bool p_strict, bool p_boundary_start, bool p_boundary_end, uindex_t& r_first, uindex_t& r_chunk_count);

bool OXTChunkIsAmongTheChunksOfRange(OXTStringRef p_chunk, OXTStringRef p_string, OXTStringRef p_delimiter, OXTStringOptions p_options, OXTRange p_range);

bool OXTChunkOffsetOfChunkInRange(OXTStringRef p_string, OXTStringRef p_needle, OXTStringRef p_delimiter, bool p_whole_matches, OXTStringOptions p_options, OXTRange p_range, uindex_t& r_offset);

void OXTChunkSkipWord(OXTStringRef p_string, OXTStringRef p_line_delimiter, OXTStringOptions p_options, bool p_skip_spaces, uindex_t& x_offset);

class OXTTextChunkIterator
{
protected:
    OXTStringRef m_text;
    OXTRange m_range;
    bool m_exhausted;
    uindex_t m_length;
    OXTStringOptions m_options;
    OXTChunkType m_chunk_type;
    
public:
    OXTTextChunkIterator(OXTStringRef p_text, OXTChunkType p_chunk_type);
    // AL-2015-02-10: [[ Bug 14532 ]] Add text chunk iterator constructor for restricted range chunk operations.
    OXTTextChunkIterator(OXTStringRef p_text, OXTChunkType p_chunk_type, OXTRange p_restriction);
    
    virtual ~OXTTextChunkIterator();
    
    OXTRange GetRange() const
    {
        return m_range;
    }
    
    bool IsExhausted() const
    {
        return m_exhausted;
    }
    
    bool CopyString(OXTStringRef& r_string) const
    {
        return OXTStringCopySubstring(m_text, m_range, r_string);
    }
    
    void SetOptions(OXTStringOptions p_options)
    {
        m_options = p_options;
    }
    
    OXTChunkType GetType() const
    {
        return m_chunk_type;
    }
    
    virtual bool Next() = 0;
    
    virtual uindex_t ChunkOffset(OXTStringRef p_needle, uindex_t p_start_offset, uindex_t *p_end_offset, bool p_whole_matches)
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
        
        // Otherwise, just iterate through the chunks.
        do
        {
            if (p_whole_matches)
            {
                if (OXTStringSubstringIsEqualTo(m_text, m_range, p_needle, m_options))
                    return t_chunk_offset;
            }
            else
            {
                if (OXTStringSubstringContains(m_text, m_range, p_needle, m_options))
                    return t_chunk_offset;
            }
            t_chunk_offset++;
        }
        while (Next() && (p_end_offset == nil || *p_end_offset < t_chunk_offset));
        
        return 0;
    }
    
    virtual uindex_t CountChunks()
    {
        uindex_t t_count = 0;
        while (Next())
            t_count++;
        
        return t_count;
    }

    virtual bool IsAmong(OXTStringRef p_needle)
    {
        if (OXTStringIsEmpty(p_needle))
            return false;
    
        while (Next())
            if (OXTStringSubstringIsEqualTo(m_text, m_range, p_needle, m_options))
                return true;
        
        // AL-2014-09-10: [[ Bug 13356 ]] If we were not 'exhausted', then there was a trailing delimiter
        //  which means empty is considered to be among the chunks.
        if (OXTStringIsEmpty(p_needle) && !m_exhausted)
            return true;
        
        return false;
    }
};

class OXTTextChunkIterator_Grapheme : public OXTTextChunkIterator
{
public:
    OXTTextChunkIterator_Grapheme(OXTStringRef p_text, OXTChunkType p_chunk_type);
    OXTTextChunkIterator_Grapheme(OXTStringRef p_text, OXTChunkType p_chunk_type, OXTRange p_restriction);
    ~OXTTextChunkIterator_Grapheme();
    
    virtual bool Next();
    virtual bool IsAmong(OXTStringRef p_needle);
};

class OXTTextChunkIterator_Codepoint : public OXTTextChunkIterator
{
public:
    OXTTextChunkIterator_Codepoint(OXTStringRef p_text, OXTChunkType p_chunk_type);
    // AL-2015-02-10: [[ Bug 14532 ]] Add text chunk iterator constructor for restricted range chunk operations.
    OXTTextChunkIterator_Codepoint(OXTStringRef p_text, OXTChunkType p_chunk_type, OXTRange p_restriction);
    ~OXTTextChunkIterator_Codepoint();
    
    virtual bool Next();
    virtual bool IsAmong(OXTStringRef p_needle);
};

class OXTTextChunkIterator_Codeunit : public OXTTextChunkIterator
{
public:
    OXTTextChunkIterator_Codeunit(OXTStringRef p_text, OXTChunkType p_chunk_type);
    // AL-2015-02-10: [[ Bug 14532 ]] Add text chunk iterator constructor for restricted range chunk operations.
    OXTTextChunkIterator_Codeunit(OXTStringRef p_text, OXTChunkType p_chunk_type, OXTRange p_restriction);
    ~OXTTextChunkIterator_Codeunit();
    
    virtual uindex_t CountChunks();
    virtual bool Next();
    virtual bool IsAmong(OXTStringRef p_needle);
    virtual uindex_t ChunkOffset(OXTStringRef p_needle, uindex_t p_start_offset, uindex_t *p_end_offset, bool p_whole_matches);
};

class OXTTextChunkIterator_Delimited : public OXTTextChunkIterator
{
    // store the number of codeunits matched in text when searching for
    //  delimiter, so that we can increment the range appropriately.
    uindex_t m_delimiter_length;
    OXTStringRef m_delimiter;
    bool m_first_chunk;
public:
    OXTTextChunkIterator_Delimited(OXTStringRef p_text, OXTChunkType p_chunk_type, OXTStringRef p_delimiter);
    // AL-2015-02-10: [[ Bug 14532 ]] Add text chunk iterator constructor for restricted range chunk operations.
    OXTTextChunkIterator_Delimited(OXTStringRef p_text, OXTChunkType p_chunk_type, OXTStringRef p_delimiter, OXTRange p_restriction);
    ~OXTTextChunkIterator_Delimited();
    
    void SetDelimiter(OXTStringRef p_delimiter)
    {
        OXTValueAssign(m_delimiter, p_delimiter);
    }
    
    virtual bool Next();
    virtual bool IsAmong(OXTStringRef p_needle);
    virtual uindex_t ChunkOffset(OXTStringRef p_needle, uindex_t p_start_offset, uindex_t *p_end_offset, bool p_whole_matches);
};

class OXTTextChunkIterator_Word : public OXTTextChunkIterator
{
    // store the number of codeunits matched in text when searching for
    //  delimiter, so that we can increment the range appropriately.
    OXTStringRef m_line_delimiter;
public:
    OXTTextChunkIterator_Word(OXTStringRef p_text, OXTChunkType p_chunk_type, OXTStringRef p_line_delimiter);
    // AL-2015-02-10: [[ Bug 14532 ]] Add text chunk iterator constructor for restricted range chunk operations.
    OXTTextChunkIterator_Word(OXTStringRef p_text, OXTChunkType p_chunk_type, OXTStringRef p_line_delimiter, OXTRange p_restriction);
    ~OXTTextChunkIterator_Word();
    
    void SetLineDelimiter(OXTStringRef p_delimiter)
    {
        OXTValueAssign(m_line_delimiter, p_delimiter);
    }
    
    virtual bool Next();
};

class OXTTextChunkIterator_ICU : public OXTTextChunkIterator
{
    OXTAutoArray<OXTRange> m_breaks;
    uindex_t m_break_position = 0;
    bool m_has_all_breaks = false;

    bool FindBreaks(OXTStringRef p_text, uindex_t p_offset);
public:
    OXTTextChunkIterator_ICU(OXTStringRef p_text, OXTChunkType p_chunk_type);
    // AL-2015-02-10: [[ Bug 14532 ]] Add text chunk iterator constructor for restricted range chunk operations.
    OXTTextChunkIterator_ICU(OXTStringRef p_text, OXTChunkType p_chunk_type, OXTRange p_restriction);
    ~OXTTextChunkIterator_ICU();
    
    // False if there was no memory for them (OXTChunkCreateTextChunkIterator gives none then)
    bool HasAllBreaks(void) const { return m_has_all_breaks; }

    virtual bool Next();
};

class OXTScriptPoint;

class OXTTextChunkIterator_Tokenized : public OXTTextChunkIterator
{
    OXTScriptPoint *m_sp;
public:
    OXTTextChunkIterator_Tokenized(OXTStringRef p_text, OXTChunkType p_chunk_type);
    // AL-2015-02-10: [[ Bug 14532 ]] Add text chunk iterator constructor for restricted range chunk operations.
    OXTTextChunkIterator_Tokenized(OXTStringRef p_text, OXTChunkType p_chunk_type, OXTRange p_restriction);
    ~OXTTextChunkIterator_Tokenized();
    
    // False if there was no memory for the part of the text it goes through
    bool HasText() const { return m_sp != nil; }
    
    virtual bool Next();
};

// Nil if there is no memory for it
OXTTextChunkIterator *OXTChunkCreateTextChunkIterator(OXTStringRef p_text, OXTRange *p_range, OXTChunkType p_chunk_type, OXTStringRef p_line_delimiter, OXTStringRef p_item_delimiter, OXTStringOptions p_options);

OXTChunkType OXTChunkTypeSimplify(OXTStringRef p_string, OXTChunkType p_type);

#endif // __OXT_FOUNDATION_CHUNK__
