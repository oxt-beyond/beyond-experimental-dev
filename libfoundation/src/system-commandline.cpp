/*                                                                     -*-c++-*-
Copyright (C) 2015 LiveCode Ltd.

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

#include <foundation-auto.h>

/* ---------------------------------------------------------------- */

/* The current command-line arguments. */
OXTProperListRef s_arguments = NULL;

/* The current command name. */
OXTStringRef s_name = NULL;

/* The current command filename. */
OXTStringRef s_filename = NULL;

/* ================================================================
 * Setters and getters
 * ================================================================ */

OXT_DLLEXPORT_DEF bool
OXTSCommandLineGetArguments (OXTProperListRef & r_arg_list)
{
	if (NULL != s_arguments)
		return OXTProperListCopy (s_arguments, r_arg_list);

	r_arg_list = OXTValueRetain (kOXTEmptyProperList);
	return true;
}

OXT_DLLEXPORT_DEF bool
OXTSCommandLineSetArguments (OXTProperListRef p_arg_list)
{
	OXTAssert (NULL != p_arg_list);
	OXTValueRelease (s_arguments);
	s_arguments = OXTValueRetain (p_arg_list);
	return true;
}

OXT_DLLEXPORT_DEF bool
OXTSCommandLineGetName (OXTStringRef & r_name)
{
	if (NULL != s_name)
		return OXTStringCopy (s_name, r_name);

	r_name = OXTValueRetain (kOXTEmptyString);
	return true;
}

OXT_DLLEXPORT_DEF bool
OXTSCommandLineSetName (OXTStringRef p_name)
{
	OXTAssert (NULL != p_name);
	OXTValueRelease (s_name);
	s_name = OXTValueRetain (p_name);
	return true;
}

OXT_DLLEXPORT_DEF bool
OXTSCommandLineGetFilename (OXTStringRef & r_filename)
{
	if (NULL != s_filename)
		return OXTStringCopy (s_filename, r_filename);

	r_filename = OXTValueRetain (kOXTEmptyString);
	return true;
}

OXT_DLLEXPORT_DEF bool
OXTSCommandLineSetFilename (OXTStringRef p_filename)
{
	OXTAssert (NULL != p_filename);
	OXTValueRelease (s_filename);
	s_filename = OXTValueRetain (p_filename);
	return true;
}

/* ================================================================
 * Set up initial values by capturing command line
 * ================================================================ */

/* The first of the strings is the name of the command, and the others are
 * its arguments. */
bool
__OXTSCommandLineSetStrings (uindex_t p_count,
                             const OXTStringRef p_strings[])
{
	if (!OXTSCommandLineSetName (0 < p_count ? p_strings[0] : kOXTEmptyString))
		return false;

	OXTAutoProperListRef t_arguments;
	if (1 < p_count)
	{
		if (!OXTProperListCreate (reinterpret_cast<const OXTValueRef *>(p_strings + 1),
		                         p_count - 1, &t_arguments))
			return false;
	}
	else
	{
		t_arguments = kOXTEmptyProperList;
	}

	return OXTSCommandLineSetArguments (*t_arguments);
}

OXT_DLLEXPORT_DEF bool
OXTSCommandLineCapture (uindex_t p_arg_count, const char *p_arg_array[])
{
	OXTAutoStringRefArray t_strings;
	if (!t_strings.New (p_arg_count))
		return false;

	for (uindex_t i = 0; i < p_arg_count; ++i)
	{
		if (!__OXTSCommandLineStringCreate (p_arg_array[i], t_strings[i]))
			return false;
	}

	return __OXTSCommandLineSetStrings (p_arg_count, t_strings.Ptr ());
}

/* ================================================================
 * Initialization
 * ================================================================ */

bool
__OXTSCommandLineInitialize (void)
{
	s_arguments = NULL;
	s_name = NULL;
	s_filename = NULL;
	return true;
}

void
__OXTSCommandLineFinalize (void)
{
	if (NULL != s_arguments)
	{
		OXTValueRelease (s_arguments);
		s_arguments = NULL;
	}
	if (NULL != s_name)
	{
		OXTValueRelease (s_name);
		s_name = NULL;
	}
	if (NULL != s_filename)
	{
		OXTValueRelease (s_filename);
		s_filename = NULL;
	}
}
