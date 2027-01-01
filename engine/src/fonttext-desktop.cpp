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
   Tom Perry (2026); its Git history and CHANGELOG.md say what changed. */

// How Linux and macOS take a text (fonttext.h)

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "fonttext.h"

////////////////////////////////////////////////////////////////////////////////

void *OXTFontTextGetHandle(OXTNameRef p_name, OXTFontStyle p_style, OXTFontStruct *p_struct)
{
    return p_struct -> fid;
}

bool OXTFontTextCopyPiece(OXTStringRef p_text, OXTRange p_range, bool p_rtl, bool p_measure, OXTStringRef& r_piece)
{
    // OXT-Beyond: Text is measured without being told its direction, as if all of it went from left to right.
    //  That is as wide as it is drawn until letters are joined, as in Arabic: put in the order from left to
    //  right each has the form that it would have beside the letter on its other side, so a word was measured
    //  with letters that it isn't drawn with (inherited from LiveCode). Such text goes its own way.
    if (p_measure && OXTFontTextIsJoined(p_text, p_range))
        return OXTStringMutableCopySubstring(p_text, p_range, r_piece);

    // This is a really ugly hack to get LTR/RTL overrides working correctly -
    // ATSUI and Pango think they know better than us and won't let us suppress
    // the BiDi algorithm they uses for text layout. So instead, we need to add
    // an LRO or RLO character in front of every single bit of text :-(
    //
    // OXT-Beyond: This is done for each word that is measured or drawn. So the piece is put together
    //  in one go, and here unless it is a long one: a string that got the three parts one after the
    //  other took longer to make than most words to measure.
    uindex_t t_length;
    t_length = OXTStringGetLength(p_text);
    t_length = p_range . offset < t_length ? OXTMin(p_range . length, t_length - p_range . offset) : 0;

    unichar_t t_short[64];
    OXTAutoArray<unichar_t> t_long;
    unichar_t *t_chars;
    t_chars = t_short;
    if (t_length > sizeof(t_short) / sizeof(t_short[0]) - 2)
    {
        // (The longest text that there can be has no room for the two)
        if (t_length > UINDEX_MAX - 2)
            return OXTErrorThrowOutOfMemory();
        if (!t_long . New(t_length + 2))
            return false;
        t_chars = t_long . Ptr();
    }

    t_chars[0] = p_rtl ? 0x202E : 0x202D;
    t_length = OXTStringGetChars(p_text, OXTRangeMake(p_range . offset, t_length), t_chars + 1);
    t_chars[t_length + 1] = 0x202C;
    return OXTStringCreateUnicodeWithChars(t_chars, t_length + 2, r_piece);
}

bool OXTFontTextGoesItsOwnWay(void)
{
    return true;
}

bool OXTFontTextPutsPiecesInOrder(void)
{
    return true;
}

////////////////////////////////////////////////////////////////////////////////
