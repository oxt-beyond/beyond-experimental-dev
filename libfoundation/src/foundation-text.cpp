/* Copyright (C) 2015 LiveCode Ltd.
 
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

#include "foundation-text.h"

#include "foundation-auto.h"

#include <atomic>

////////////////////////////////////////////////////////////////////////////////

// What is known about a character
enum
{
    kMCTextCharIsKnown = 1 << 0,
    
    // A run begins with it.
    kMCTextCharIsBase = 1 << 1,
    
    // It stays what it is when it is alone in its run.
    kMCTextCharIsComposed = 1 << 2,
    
    // It becomes another one when the case is folded.
    kMCTextCharIsFolded = 1 << 3,
};

// The same for each character of the first plane, once somebody has asked. (More
// than one thread may find it out at the same time. They write the same.)
static std::atomic<uint8_t> s_char_infos[0x10000];

static inline bool __MCTextIsSurrogate(codepoint_t p_codepoint)
{
    return p_codepoint >= 0xD800 && p_codepoint < 0xE000;
}

static codepoint_t __MCTextFold(codepoint_t p_codepoint)
{
    if (p_codepoint < 0x80)
        return p_codepoint >= 'A' && p_codepoint <= 'Z' ? p_codepoint + ('a' - 'A') : p_codepoint;
    
    // (One codepoint becomes one, so a sharp s does not become "ss".)
    return MCUnicodeGetCharacterProperty(p_codepoint, kMCUnicodePropertySimpleCaseFolding);
}

static uint8_t __MCTextFindInfo(codepoint_t p_codepoint)
{
    uint8_t t_info;
    t_info = kMCTextCharIsKnown;
    
    // (White space is a base character that the property doesn't always include.)
    if (MCUnicodeGetBinaryProperty(p_codepoint, kMCUnicodePropertyGraphemeBase) ||
        MCUnicodeGetBinaryProperty(p_codepoint, kMCUnicodePropertyWhiteSpace))
        t_info |= kMCTextCharIsBase;
    
    if (MCUnicodeCodepointIsNormalisedNFC(p_codepoint))
        t_info |= kMCTextCharIsComposed;
    
    if (__MCTextFold(p_codepoint) != p_codepoint)
        t_info |= kMCTextCharIsFolded;
    
    return t_info;
}

static inline uint8_t __MCTextGetInfo(codepoint_t p_codepoint)
{
    if (p_codepoint >= 0x10000)
        return __MCTextFindInfo(p_codepoint);
    
    uint8_t t_info;
    t_info = s_char_infos[p_codepoint] . load(std::memory_order_relaxed);
    if (t_info == 0)
    {
        t_info = __MCTextFindInfo(p_codepoint);
        s_char_infos[p_codepoint] . store(t_info, std::memory_order_relaxed);
    }
    return t_info;
}

// The same for what becomes of the codepoint when the case is folded, if it is.
static inline uint8_t __MCTextGetInfo(codepoint_t& x_codepoint, bool p_fold)
{
    uint8_t t_info;
    t_info = __MCTextGetInfo(x_codepoint);
    if (p_fold && (t_info & kMCTextCharIsFolded) != 0)
    {
        x_codepoint = __MCTextFold(x_codepoint);
        t_info = __MCTextGetInfo(x_codepoint);
    }
    return t_info;
}

////////////////////////////////////////////////////////////////////////////////

MCTextReader::MCTextReader(const void *p_chars, uindex_t p_length, bool p_native, MCUnicodeCompareOption p_option, bool p_from_end)
  : m_chars(p_chars), m_length(p_length), m_native(p_native),
    m_fold(p_option == kMCUnicodeCompareOptionFolded || p_option == kMCUnicodeCompareOptionCaseless),
    // (Native characters are composed ones.)
    m_compose(!p_native && (p_option == kMCUnicodeCompareOptionNormalised || p_option == kMCUnicodeCompareOptionCaseless)),
    m_from_end(p_from_end),
    m_position(0), m_peeked(0), m_peeked_length(0),
    m_run(nil), m_run_length(0), m_run_read(0), m_run_length_in_text(0)
{
}

MCTextReader::~MCTextReader()
{
    if (m_run != nil)
        MCMemoryDeleteArray(m_run);
}

void MCTextReader::MoveTo(uindex_t p_position)
{
    m_position = p_position;
    m_peeked = 0;
    m_peeked_length = 0;
    m_run_length = 0;
}

void MCTextReader::SkipTo(codepoint_t p_codepoint)
{
    if (m_from_end || m_run_length != 0)
        return;
    
    const unichar_t *t_units;
    t_units = static_cast<const unichar_t *>(m_chars);
    
    uindex_t t_position;
    t_position = m_position;
    if (m_native)
    {
        while (t_position < m_length)
        {
            codepoint_t t_codepoint;
            t_codepoint = MCUnicodeMapFromNative(static_cast<const char_t *>(m_chars)[t_position]);
            if (m_fold)
                __MCTextGetInfo(t_codepoint, true);
            if (t_codepoint == p_codepoint)
                break;
            
            t_position++;
        }
    }
    else if (!m_compose)
    {
        while (t_position < m_length &&
               !__MCTextIsSurrogate(t_units[t_position]) &&
               (m_fold ? __MCTextFold(t_units[t_position]) : t_units[t_position]) != p_codepoint)
            t_position++;
    }
    else if (t_position < m_length && !__MCTextIsSurrogate(t_units[t_position]))
    {
        codepoint_t t_codepoint;
        uint8_t t_info;
        t_codepoint = t_units[t_position];
        t_info = __MCTextGetInfo(t_codepoint, m_fold);
        while (t_codepoint != p_codepoint && (t_info & kMCTextCharIsComposed) != 0)
        {
            if (t_position + 1 == m_length)
            {
                t_position = m_length;
                break;
            }
            
            // It is a run of its own if another one begins after it. (Half of a
            // surrogate pair does not begin one.)
            t_codepoint = t_units[t_position + 1];
            t_info = __MCTextGetInfo(t_codepoint, m_fold);
            if ((t_info & kMCTextCharIsBase) == 0)
                break;
            
            t_position++;
        }
    }
    
    if (t_position != m_position)
        MoveTo(t_position);
}

bool MCTextReader::IsRunAt(uindex_t p_position) const
{
    if (p_position == m_length)
        return true;
    
    codepoint_t t_unit;
    t_unit = static_cast<const unichar_t *>(m_chars)[p_position];
    
    if (!m_compose)
        return !MCUnicodeCodepointIsTrailingSurrogate(t_unit);
    
    return (__MCTextGetInfo(t_unit, m_fold) & kMCTextCharIsBase) != 0;
}

void MCTextReader::SkipSame(MCTextReader& x_first, MCTextReader& x_second)
{
    if (x_first . m_native || x_second . m_native)
        return;
    
    const unichar_t *t_first, *t_second;
    t_first = static_cast<const unichar_t *>(x_first . m_chars);
    t_second = static_cast<const unichar_t *>(x_second . m_chars);
    
    uindex_t t_length, t_same;
    t_length = MCMin(x_first . m_length, x_second . m_length);
    t_same = 0;
    while (t_same < t_length && t_first[t_same] == t_second[t_same])
        t_same++;
    
    // The last character that is the same may join with what comes after it.
    while (t_same > 0 && !(x_first . IsRunAt(t_same) && x_second . IsRunAt(t_same)))
        t_same--;
    
    x_first . MoveTo(t_same);
    x_second . MoveTo(t_same);
}

void MCTextReader::Advance()
{
    if (m_peeked_length == 0)
        Load();
    
    if (m_run_length == 0)
        m_position += m_peeked_length;
    else
    {
        m_run_read += m_peeked_length;
        if (m_run_read == m_run_length)
        {
            m_position += m_run_length_in_text;
            m_run_length = 0;
        }
    }
    
    m_peeked = 0;
    m_peeked_length = 0;
}

uindex_t MCTextReader::GetPosition() const
{
    if (m_run_length == 0 || m_run_read == 0)
        return m_position;
    
    uindex_t t_start, t_finish;
    if (m_from_end)
    {
        if (FindInText(m_run_length - m_run_read - 1, m_run_length - m_run_read, t_start, t_finish))
            return m_length - t_finish;
    }
    else if (FindInText(m_run_read, m_run_read + 1, t_start, t_finish))
        return t_start;
    
    return m_position + MCMin(m_run_read, m_run_length_in_text - 1);
}

uindex_t MCTextReader::GetReadLength() const
{
    if (m_run_length == 0 || m_run_read == 0)
        return m_position;
    
    uindex_t t_start, t_finish;
    if (m_from_end)
    {
        if (FindInText(m_run_length - m_run_read, m_run_length, t_start, t_finish))
            return m_length - t_start;
    }
    else if (FindInText(0, m_run_read, t_start, t_finish))
        return t_finish;
    
    return m_position + m_run_length_in_text;
}

MCTextReader::Place MCTextReader::GetPlace() const
{
    Place t_place;
    t_place . position = m_position;
    t_place . run_read = m_run_length == 0 ? 0 : m_run_read;
    return t_place;
}

void MCTextReader::ReturnTo(const Place& p_place)
{
    // The run may be the one that the cursor is in already.
    if (m_run_length == 0 || m_position != p_place . position)
    {
        MoveTo(p_place . position);
        if (p_place . run_read != 0)
            ComposeRun();
    }
    
    m_run_read = p_place . run_read;
    m_peeked = 0;
    m_peeked_length = 0;
}

// A character of a run, or one of those that it can be taken apart into
struct MCTextRunPart
{
    codepoint_t codepoint;
    int32_t combining_class;
    
    // Where the character is in the text
    uindex_t start;
    uindex_t finish;
};

// Reads a codepoint of UTF-16, and returns how many units it takes.
static inline uindex_t __MCTextReadCodepoint(const unichar_t *p_units, uindex_t p_length, codepoint_t& r_codepoint)
{
    if (p_length >= 2 &&
        MCUnicodeCodepointIsLeadingSurrogate(p_units[0]) &&
        MCUnicodeCodepointIsTrailingSurrogate(p_units[1]))
    {
        r_codepoint = MCUnicodeSurrogatesToCodepoint(p_units[0], p_units[1]);
        return 2;
    }
    
    // (One half of a surrogate pair on its own is a codepoint as well.)
    r_codepoint = p_units[0];
    return 1;
}

static bool __MCTextTakeApart(codepoint_t p_codepoint, uindex_t p_start, uindex_t p_finish, MCAutoArray<MCTextRunPart>& x_parts)
{
    unichar_t t_units[2];
    uindex_t t_length;
    t_length = MCStringCodepointToSurrogates(p_codepoint, t_units);
    
    MCAutoArray<unichar_t> t_apart;
    if (!MCUnicodeNormaliseNFD(t_units, t_length, t_apart . PtrRef(), t_apart . SizeRef()))
        return false;
    
    uindex_t t_index;
    t_index = 0;
    while (t_index < t_apart . Size())
    {
        MCTextRunPart t_part;
        t_index += __MCTextReadCodepoint(t_apart . Ptr() + t_index, t_apart . Size() - t_index, t_part . codepoint);
        t_part . combining_class = MCUnicodeGetIntegerProperty(t_part . codepoint, kMCUnicodePropertyCanonicalCombiningClass);
        t_part . start = p_start;
        t_part . finish = p_finish;
        if (!x_parts . Push(t_part))
            return false;
    }
    
    return true;
}

// NFC takes the characters of a run apart, puts the accents in their order, and puts
// together what it can. So where does a codepoint of the run come from? It is taken
// apart again, and each part is the first one like it that no other codepoint has had.
bool MCTextReader::FindInText(uindex_t p_run_start, uindex_t p_run_finish, uindex_t& r_start, uindex_t& r_finish) const
{
    const unichar_t *t_units;
    t_units = static_cast<const unichar_t *>(m_chars);
    
    uindex_t t_index, t_end;
    t_index = m_from_end ? m_length - m_position - m_run_length_in_text : m_position;
    t_end = t_index + m_run_length_in_text;
    
    MCAutoArray<MCTextRunPart> t_parts;
    while (t_index < t_end)
    {
        codepoint_t t_codepoint;
        uindex_t t_length;
        t_length = __MCTextReadCodepoint(t_units + t_index, t_end - t_index, t_codepoint);
        __MCTextGetInfo(t_codepoint, m_fold);
        if (!__MCTextTakeApart(t_codepoint, t_index, t_index + t_length, t_parts))
            return false;
        t_index += t_length;
    }
    
    // Accents of the same class stay in the order in which they are.
    for (uindex_t i = 1; i < t_parts . Size(); i++)
        for (uindex_t j = i; j > 0 && t_parts[j] . combining_class != 0 && t_parts[j - 1] . combining_class > t_parts[j] . combining_class; j--)
        {
            MCTextRunPart t_part;
            t_part = t_parts[j];
            t_parts[j] = t_parts[j - 1];
            t_parts[j - 1] = t_part;
        }
    
    // (There is no such codepoint.)
    static const codepoint_t kTaken = UINT32_MAX;
    uindex_t t_first;
    t_first = 0;
    
    r_start = t_end;
    r_finish = 0;
    t_index = 0;
    while (t_index < p_run_finish)
    {
        codepoint_t t_codepoint;
        t_index += __MCTextReadCodepoint(m_run + t_index, m_run_length - t_index, t_codepoint);
        
        MCAutoArray<MCTextRunPart> t_own_parts;
        if (!__MCTextTakeApart(t_codepoint, 0, 0, t_own_parts))
            return false;
        
        for (uindex_t i = 0; i < t_own_parts . Size(); i++)
        {
            uindex_t t_part;
            t_part = t_first;
            while (t_part < t_parts . Size() && t_parts[t_part] . codepoint != t_own_parts[i] . codepoint)
                t_part++;
            if (t_part == t_parts . Size())
                return false;
            
            t_parts[t_part] . codepoint = kTaken;
            while (t_first < t_parts . Size() && t_parts[t_first] . codepoint == kTaken)
                t_first++;
            
            if (t_index > p_run_start)
            {
                r_start = MCMin(r_start, t_parts[t_part] . start);
                r_finish = MCMax(r_finish, t_parts[t_part] . finish);
            }
        }
    }
    
    return true;
}

inline uindex_t MCTextReader::Decode(uindex_t p_position, codepoint_t& r_codepoint, uint8_t& r_info) const
{
    uindex_t t_index, t_length;
    t_index = m_from_end ? m_length - p_position - 1 : p_position;
    t_length = 1;
    
    codepoint_t t_codepoint;
    if (m_native)
        t_codepoint = MCUnicodeMapFromNative(static_cast<const char_t *>(m_chars)[t_index]);
    else
    {
        const unichar_t *t_units;
        t_units = static_cast<const unichar_t *>(m_chars) + t_index;
        t_codepoint = t_units[0];
        
        // (One half of a surrogate pair on its own is a codepoint as well.)
        if (__MCTextIsSurrogate(t_codepoint) && p_position + 1 < m_length)
        {
            if (m_from_end)
                t_units--;
            if (MCUnicodeCodepointIsLeadingSurrogate(t_units[0]) &&
                MCUnicodeCodepointIsTrailingSurrogate(t_units[1]))
            {
                t_codepoint = MCUnicodeSurrogatesToCodepoint(t_units[0], t_units[1]);
                t_length = 2;
            }
        }
    }
    
    r_info = 0;
    if (m_fold || m_compose)
        r_info = __MCTextGetInfo(t_codepoint, m_fold);
    
    r_codepoint = t_codepoint;
    return t_length;
}

// Looks at the codepoint at the cursor.
void MCTextReader::Load()
{
    if (m_run_length != 0)
    {
        LoadFromRun();
        return;
    }
    
    if (m_position >= m_length)
        return;
    
    uint8_t t_info;
    m_peeked_length = Decode(m_position, m_peeked, t_info);
    
    if (!m_compose)
        return;
    
    // Is it a run of its own, which stays what it is? Going backwards, a run ends
    // with the character that it begins with.
    if ((t_info & kMCTextCharIsComposed) != 0)
    {
        if (m_from_end)
        {
            if ((t_info & kMCTextCharIsBase) != 0)
                return;
        }
        else
        {
            if (m_position + m_peeked_length >= m_length)
                return;
            
            codepoint_t t_next;
            uint8_t t_next_info;
            Decode(m_position + m_peeked_length, t_next, t_next_info);
            if ((t_next_info & kMCTextCharIsBase) != 0)
                return;
        }
    }
    
    ComposeRun();
}

void MCTextReader::LoadFromRun()
{
    uindex_t t_left;
    t_left = m_run_length - m_run_read;
    
    m_peeked_length = 1;
    m_peeked = m_from_end ? m_run[t_left - 1] : m_run[m_run_read];
    
    if (t_left >= 2)
    {
        const unichar_t *t_units;
        t_units = m_from_end ? m_run + t_left - 2 : m_run + m_run_read;
        if (MCUnicodeCodepointIsLeadingSurrogate(t_units[0]) &&
            MCUnicodeCodepointIsTrailingSurrogate(t_units[1]))
        {
            m_peeked = MCUnicodeSurrogatesToCodepoint(t_units[0], t_units[1]);
            m_peeked_length = 2;
        }
    }
}

// Puts the characters of the run at the cursor together.
void MCTextReader::ComposeRun()
{
    // There may be any number of accents after a letter. As ICU does it, a run ends
    // after so many units.
    enum { kMaxRunLength = 256 };
    
    // (Going backwards, the run is put in from the end.)
    unichar_t t_units[kMaxRunLength];
    uindex_t t_length, t_position;
    t_length = 0;
    t_position = m_position;
    while (t_position < m_length)
    {
        codepoint_t t_codepoint;
        uint8_t t_info;
        uindex_t t_length_in_text;
        t_length_in_text = Decode(t_position, t_codepoint, t_info);
        
        bool t_is_base;
        t_is_base = (t_info & kMCTextCharIsBase) != 0;
        if (t_is_base && !m_from_end && t_length != 0)
            break;
        
        unichar_t t_codepoint_units[2];
        uindex_t t_unit_count;
        t_unit_count = MCStringCodepointToSurrogates(t_codepoint, t_codepoint_units);
        if (t_length + t_unit_count > kMaxRunLength)
            break;
        
        t_length += t_unit_count;
        MCMemoryCopy(m_from_end ? t_units + kMaxRunLength - t_length : t_units + t_length - t_unit_count,
                     t_codepoint_units, t_unit_count * sizeof(unichar_t));
        t_position += t_length_in_text;
        
        if (t_is_base && m_from_end)
            break;
    }
    
    const unichar_t *t_run;
    t_run = m_from_end ? t_units + kMaxRunLength - t_length : t_units;
    
    if (m_run != nil)
    {
        MCMemoryDeleteArray(m_run);
        m_run = nil;
    }
    
    if (!MCUnicodeNormaliseNFC(t_run, t_length, m_run, m_run_length))
    {
        // There is no memory for it, so its characters are read as they are.
        m_run_length = 0;
        return;
    }
    
    m_run_read = 0;
    m_run_length_in_text = t_position - m_position;
    LoadFromRun();
}

////////////////////////////////////////////////////////////////////////////////
