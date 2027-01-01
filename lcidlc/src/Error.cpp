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
   Seth Morrow (2027); its Git history and CHANGELOG.md say what changed. */

#include <stdio.h>
#include <stdlib.h>

#include "foundation.h"
#include "Value.h"
#include "Error.h"

////////////////////////////////////////////////////////////////////////////////

bool Throw(uint32_t p_code)
{
	return false;
}

bool ThrowWithHint(uint32_t p_code, ValueRef p_hint)
{
	return false;
}

void OutOfMemory(void)
{
	fprintf(stderr, "lcidlc: error: out of memory\n");
	exit(1);
}

////////////////////////////////////////////////////////////////////////////////
