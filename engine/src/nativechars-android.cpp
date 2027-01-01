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

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

// The small letter and the capital of each character of native text, as Android's C library has
// them (nativechars.cpp says more). What kind of character it is, sysdefs.h asks the library

////////////////////////////////////////////////////////////////////////////////

static uint1 *make_table(int (*p_change)(int))
{
	uint1 *t_table = new uint1[256];
	for (int i = 0; i < 256; i++)
		t_table[i] = uint1(p_change(i));
	return t_table;
}

uint1 *OXTlowercasingtable = make_table(tolower);
uint1 *OXTuppercasingtable = make_table(toupper);

////////////////////////////////////////////////////////////////////////////////
