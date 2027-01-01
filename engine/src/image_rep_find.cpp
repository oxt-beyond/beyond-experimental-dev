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

#include "filepath.h"
#include "image.h"
#include "image_rep.h"
#include "module-resources.h"
#include "osspec.h"
#include "stack.h"

////////////////////////////////////////////////////////////////////////////////

// The picture that a filename, an address or the name of a resource means

bool OXTImageGetRepForReferenceWithStackContext(OXTStringRef p_reference, OXTStack *p_stack, OXTImageRep *&r_rep)
{
	bool t_success = true;
	
	OXTImageRep *t_rep;
	t_rep = nil;
	
    OXTAutoStringRef t_prefixless;
	// skip over any file: / binfile: url prefix
	if (OXTStringBeginsWith(p_reference, OXTSTR("file:"), kOXTStringOptionCompareCaseless))
    {
		if (!OXTStringCopySubstring(p_reference, OXTRangeMake(5, UINDEX_MAX), &t_prefixless))
			return false;
        p_reference = *t_prefixless;
    }
	else if (OXTStringBeginsWith(p_reference, OXTSTR("binfile:"), kOXTStringOptionCompareCaseless))
    {
		if (!OXTStringCopySubstring(p_reference, OXTRangeMake(8, UINDEX_MAX), &t_prefixless))
			return false;
        p_reference = *t_prefixless;
    }

	if (OXTPathIsRemoteURL(p_reference))
		t_success = OXTImageRepGetReferenced(p_reference, t_rep);
	else
		t_success = OXTImageGetRepForFileWithStackContext(p_reference, p_stack, t_rep);
	
	if (t_success)
		r_rep = t_rep;
	
	return t_success;
}

bool OXTImageGetRepForFileWithStackContext(OXTStringRef p_filename, OXTStack *p_stack, OXTImageRep *&r_rep)
{
	bool t_success;
	
	OXTImageRep *t_rep;
	t_rep = nil;
	
	// with local filenames, first check if absolute path
	if (OXTPathIsAbsolute(p_filename))
		t_success = OXTImageRepGetDensityMapped(p_filename, t_rep);
	else
	{
		// else try to resolve from stack file location
		OXTAutoStringRef t_path;
		t_success = p_stack->resolve_relative_path(p_filename, &t_path);
		if (t_success && OXTS_exists(*t_path, True))
			t_success = OXTImageRepGetDensityMapped(*t_path, t_rep);
		
		// else try to resolve from current folder
		if (t_success && t_rep == nil)
		{
			OXTAutoStringRef t_resolved;
			t_success = OXTS_resolvepath(p_filename, &t_resolved);
			if (t_success)
				t_success = OXTImageRepGetDensityMapped(*t_resolved, t_rep);
		}
	}
	
	if (t_success)
		r_rep = t_rep;
	
	return t_success;
}

bool OXTImageGetRepForResource(OXTStringRef p_resource_file, OXTImageRep *&r_rep)
{
	OXTAutoStringRef t_path;
	if (!OXTResourceResolvePath(p_resource_file, &t_path))
		return false;
	
	return OXTImageRepGetDensityMapped(*t_path, r_rep);
}

////////////////////////////////////////////////////////////////////////////////
