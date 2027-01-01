/*                                                                     -*-c++-*-
Copyright (C) 2016 LiveCode Ltd.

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

#include "system-private.h"

#include <errno.h>

OXT_DLLEXPORT_DEF void
OXTSErrorReset ()
{
	errno = 0;
}

OXT_DLLEXPORT_DEF uint32_t
OXTSErrorGetCode ()
{
	return errno;
}

OXT_DLLEXPORT_DEF bool
OXTSErrorGetDescription (uint32_t p_code,
                        OXTStringRef& r_description)
{
	return OXTStringCreateWithCString(strerror(p_code),
	                                 r_description);
}
