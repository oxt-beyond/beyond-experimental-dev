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

#ifndef __OXT_FONTTEXT__
#define __OXT_FONTTEXT__

#include "font.h"
#include "foundation-unicode.h"

// What font.cpp asks of the library that measures and draws a system's text:
//
//   fonttext-desktop.cpp     Pango on Linux and Core Text on macOS
//   fonttext-win32.cpp       Uniscribe on Windows
//   fonttext-freetype.cpp    HarfBuzz on Android and in a web page

struct OXTFontStruct;

// The font of this name and style as the system's own libraries know it, which is either in
// its structure or found by the two
void *OXTFontTextGetHandle(OXTNameRef p_name, OXTFontStyle p_style, OXTFontStruct *p_struct);

// A piece of a text, as the library has to be given it to draw it in this direction, or to
// measure it
bool OXTFontTextCopyPiece(OXTStringRef p_text, OXTRange p_range, bool p_rtl, bool p_measure, OXTStringRef& r_piece);

// Whether a piece with letters that are joined, as in Arabic, is measured in the direction
// that its letters have, whatever it is told
bool OXTFontTextGoesItsOwnWay(void);

// Whether the library puts a text in order that goes from left to right in one piece and from
// right to left in another
bool OXTFontTextPutsPiecesInOrder(void);

// Whether letters in this part of a text are joined
inline bool OXTFontTextIsJoined(OXTStringRef p_text, OXTRange p_range)
{
    codepoint_t t_letter;
    return !OXTStringIsNative(p_text) &&
            OXTUnicodeFindJoiningLetter(OXTStringGetCharPtr(p_text) + p_range.offset, p_range.length, t_letter);
}

#endif
