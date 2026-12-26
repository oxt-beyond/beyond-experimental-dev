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

#ifndef __MC_FOUNDATION_TEXT_
#define __MC_FOUNDATION_TEXT_


#include "foundation.h"
#include "foundation-unicode.h"


// OXT-Beyond: this was a chain of filters on the heap, each of which asked the one
//   before it for the next codepoint.
//
// Reads a text codepoint by codepoint, as comparing it with another one takes it:
// with the case folded and with the characters that join put together (NFC), as
// the options say. It reads forwards, or backwards from the end.
//
// Characters join within a run only: a character, and those after it that it may
// join with, as accents. Most runs are one character that stays what it is, and
// these are read from the text as they are.
class MCTextReader
{
public:
    
    // (The text has to stay where it is for as long as it is read.)
    MCTextReader(const void *p_chars, uindex_t p_length, bool p_native, MCUnicodeCompareOption p_option, bool p_from_end = false);
    ~MCTextReader();
    
    // Whether there is a codepoint at the cursor.
    bool HasData() const
    {
        return m_position < m_length;
    }
    
    // Returns the codepoint at the cursor, or zero when the text has ended.
    codepoint_t Peek()
    {
        if (m_peeked_length == 0)
            Load();
        return m_peeked;
    }
    
    // Moves the cursor behind the codepoint that it is at.
    void Advance();
    
    // Returns how much of the text is before the character that the codepoint at the
    // cursor comes from, or behind it when going backwards. (For the first codepoint
    // of a run that is where the run begins.)
    uindex_t GetPosition() const;
    
    // Returns how much of the text it takes to have all that has been read. That is a
    // whole character when only a part of it has been read, since NFC makes two
    // codepoints or more of some, such as a Hebrew shin with its dot.
    uindex_t GetReadLength() const;
    
    // Moves the cursor to somewhere else in the text.
    void MoveTo(uindex_t p_position);
    
    // Where the cursor is, which can be within a run that was put together, and back
    // to there.
    struct Place
    {
        uindex_t position;
        uindex_t run_read;
    };
    
    Place GetPlace() const;
    void ReturnTo(const Place& p_place);
    
    // Moves the cursor over what is quickly seen not to be the given codepoint. Where
    // it stops can be that codepoint, something that has to be looked at more
    // closely, or the end of the text. (Going backwards it stays where it is.)
    void SkipTo(codepoint_t p_codepoint);
    
    // Moves the cursors of two texts over what is the same in both, as far as that
    // is quickly seen. Both have to be at the start, and to be read alike.
    static void SkipSame(MCTextReader& x_first, MCTextReader& x_second);
    
private:
    
    const void *m_chars;
    uindex_t m_length;
    bool m_native : 1;
    bool m_fold : 1;
    bool m_compose : 1;
    bool m_from_end : 1;
    
    // How much of the text is before the cursor, or before the run that it is in.
    uindex_t m_position;
    
    // The codepoint at the cursor, and how many units it takes. That is zero when
    // it has not been looked at yet.
    codepoint_t m_peeked;
    uindex_t m_peeked_length;
    
    // The run that the cursor is in, if it had to be put together, how much of it
    // has been read (from its end when going backwards) and how much it takes in
    // the text.
    unichar_t *m_run;
    uindex_t m_run_length;
    uindex_t m_run_read;
    uindex_t m_run_length_in_text;
    
    // Reads a codepoint of the text that is p_position after its start, or before
    // its end. Returns how many units it takes.
    uindex_t Decode(uindex_t p_position, codepoint_t& r_codepoint, uint8_t& r_info) const;
    
    // Whether a run begins that many units after the start, or the text ends there
    // (if this is quickly seen).
    bool IsRunAt(uindex_t p_position) const;
    
    void Load();
    void LoadFromRun();
    void ComposeRun();
    
    // Finds the characters of the text that a part of the run comes from.
    bool FindInText(uindex_t p_run_start, uindex_t p_run_finish, uindex_t& r_start, uindex_t& r_finish) const;
    
    MCTextReader(const MCTextReader&);
    MCTextReader& operator = (const MCTextReader&);
};

#endif
