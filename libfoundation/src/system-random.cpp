/*                                                                     -*-c++-*-
Copyright (C) 2003-2015 LiveCode Ltd.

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

#include <foundation-math.h>

/* ================================================================
 * Random value generation
 * ================================================================ */

OXT_DLLEXPORT_DEF bool
OXTSRandomData (uindex_t p_length, OXTDataRef & r_data)
{
	if (p_length == 0)
		return OXTDataCreateWithBytes (nil, 0, r_data);

	OXTAutoArray<byte_t> t_bytes;
	if (!t_bytes.New (p_length) ||
	    !__OXTSRandomBytes (t_bytes.Ptr (), p_length))
		return false;

	byte_t *t_buffer;
	uindex_t t_length;
	t_bytes.Take (t_buffer, t_length);
	if (OXTDataCreateWithBytesAndRelease (t_buffer, t_length, r_data))
		return true;

	OXTMemoryDeleteArray (t_buffer);
	return false;
}

OXT_DLLEXPORT_DEF real64_t
OXTSRandomReal (void)
{
	real64_t t_random_bytes;
	int t_ignored;

	/* Ensure that if we can't obtain a valid random number, the
	 * return value is obviously useless.  __OXTSRandomBytes() should
	 * have thrown an error. */
	do {
		if (!__OXTSRandomBytes (&t_random_bytes, sizeof (t_random_bytes)))
			return NAN;
	}
	while (!isfinite (t_random_bytes));

	/* Convert the value to a value in the range [0, 1).  frexp(3)
	 * always returns a value with absolute value in the range [0.5,
	 * 1). */
	real64_t value = frexp (copysign (t_random_bytes, 1), &t_ignored);
	return (value * 2 - 1);
}
