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

#include "external.h"

////////////////////////////////////////////////////////////////////////////////

extern bool revandroid_loadExternalLibrary(OXTStringRef p_external, OXTStringRef& r_filename);

// Java finds a library of the app by its name alone, and loads it
bool OXTExternalFindFile(OXTStringRef p_external, OXTStringRef& r_filename)
{
	// MW-2013-08-07: [[ ExternalsApiV5 ]] Make sure we only use the leaf name
	//   of the external when loading.
	uindex_t t_length = OXTStringGetLength(p_external);
	uindex_t t_slash;
	OXTAutoStringRef t_leaf;
	if (!OXTStringLastIndexOfChar(p_external, '/', t_length, kOXTStringOptionCompareExact, t_slash))
		t_leaf = p_external;
	else if (!OXTStringCopySubstring(p_external, OXTRangeMakeMinMax(t_slash + 1, t_length), &t_leaf))
		return false;

	OXTAutoStringRef t_filename;
	if (!revandroid_loadExternalLibrary(*t_leaf, &t_filename))
		return false;

	// Don't try and load any drivers as externals.
	if (OXTStringBeginsWithCString(*t_leaf, (const char_t *)"db", kOXTStringOptionCompareExact))
	{
		r_filename = nil;
		return true;
	}

	r_filename = t_filename . Take();
	return true;
}

////////////////////////////////////////////////////////////////////////////////
