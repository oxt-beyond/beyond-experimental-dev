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
   Seth Morrow (2026) and Emily-Elizabeth Howard (2026); its Git history and
   CHANGELOG.md say what changed. */

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "objdefs.h"
#include "parsedef.h"

#include "osspec.h"
#include "stack.h"
#include "nomemory.h"

////////////////////////////////////////////////////////////////////////////////

// Which file is meant by a path that starts at the folder of a stack's file, or at the current folder

bool OXTStack::resolve_relative_path(OXTStringRef p_path, OXTStringRef& r_resolved)
{
    if (OXTStringIsEmpty(p_path))
    {
        // PM-2015-01-26: [[ Bug 14437 ]] If we clear the player filename in the property inspector or by script, make sure we resolve empty, to prevent a crash
        r_resolved = OXTValueRetain(kOXTEmptyString);
		return false;
    }

	OXTStringRef t_stack_filename;
	t_stack_filename = getfilename();
	if (OXTStringIsEmpty(t_stack_filename))
	{
		OXTStack *t_parent_stack;
		t_parent_stack = static_cast<OXTStack *>(getparent());
		if (t_parent_stack != NULL)
			t_stack_filename = t_parent_stack -> getfilename();
	}

	if (!OXTStringIsEmpty(t_stack_filename))
	{
		uindex_t t_slash;
        if (OXTStringLastIndexOfChar(t_stack_filename, '/', UINDEX_MAX, kOXTCompareExact, t_slash))
        {
            // If the relative path begins with "./" or ".\", we must remove this, otherwise
			// certain system calls will get confused by the path.
			uindex_t t_start = 0;
			if (OXTStringBeginsWith(p_path, OXTSTR("./"), kOXTCompareExact) || OXTStringBeginsWith(p_path, OXTSTR(".\\"), kOXTCompareExact))
				t_start = 2;

			// (Without memory for it there is no such file, and the script gets an error once its
			// statement is over.)
			OXTRange t_folder = OXTRangeMake(0, t_slash + 1);
			OXTRange t_rest = OXTRangeMakeMinMax(t_start, OXTStringGetLength(p_path));
			if (OXTStringFormat(r_resolved, "%*@%*@", &t_folder, t_stack_filename, &t_rest, p_path))
				return true;
			OXTNoMemoryTellScript();
		}
	}
    
    return false;
}

// PM-2015-01-26: [[ Bug 14435 ]] Make possible to set the filename using a relative path to the default folder
bool OXTStack::resolve_relative_path_to_default_folder(OXTStringRef p_path, OXTStringRef &r_resolved)
{
    if (OXTStringIsEmpty(p_path))
		return false;
	
	// If the relative path begins with "./" or ".\", we must remove this, otherwise
    // certain system calls will get confused by the path.
    uindex_t t_start_index;
    OXTAutoStringRef t_cur_dir;

    if (OXTStringBeginsWith(p_path, OXTSTR("./"), kOXTCompareExact)
            || OXTStringBeginsWith(p_path, OXTSTR(".\\"), kOXTCompareExact))
        t_start_index = 2;
    else
        t_start_index = 0;
	
    OXTS_getcurdir(&t_cur_dir);

    OXTRange t_range;
    t_range = OXTRangeMakeMinMax(t_start_index, OXTStringGetLength(p_path));
    return OXTStringFormat(r_resolved, "%@/%*@", *t_cur_dir, &t_range, p_path);
}

// OK-2009-01-09: [[Bug 1161]]
// This function will attempt to resolve the specified filename relative to the stack
// and will either return an absolute path if the filename was found relative to the stack,
// or a copy of the original buffer. The returned buffer should be freed by the caller.
bool OXTStack::resolve_filename(OXTStringRef p_filename, OXTStringRef& r_resolved)
{
    OXTAutoStringRef t_filename;
    if (resolve_relative_path(p_filename, &t_filename))
    {
        if (OXTS_exists(*t_filename, True))
        {
            r_resolved = OXTValueRetain(*t_filename);
            return true;
        }
    }
    
	r_resolved = OXTValueRetain(p_filename);
	return true;
}

////////////////////////////////////////////////////////////////////////////////
