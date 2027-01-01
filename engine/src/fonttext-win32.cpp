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

// How Windows takes a text (fonttext.h)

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

// Another ugly hack - this time, to avoid incoming strings being coerced
// into Unicode strings needlessly (because the drawing code uses unichars).
// Do a mutable copy (to ensure an actual copy) before drawing.
bool OXTFontTextCopyPiece(OXTStringRef p_text, OXTRange p_range, bool p_rtl, bool p_measure, OXTStringRef& r_piece)
{
    return OXTStringMutableCopySubstring(p_text, p_range, r_piece);
}

bool OXTFontTextGoesItsOwnWay(void)
{
    return false;
}

bool OXTFontTextPutsPiecesInOrder(void)
{
    return true;
}

////////////////////////////////////////////////////////////////////////////////
