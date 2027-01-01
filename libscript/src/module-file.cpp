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

#include <foundation.h>
#include <foundation-system.h>
#include <foundation-auto.h>

////////////////////////////////////////////////////////////////////////////////

extern "C" OXT_DLLEXPORT_DEF void
OXTFileExecGetContents (OXTStringRef p_path, OXTDataRef & r_data)
{
	(void)OXTSFileGetContents (p_path, r_data);
}

extern "C" OXT_DLLEXPORT_DEF void
OXTFileExecSetContents (OXTDataRef p_contents, OXTStringRef p_path)
{
	(void)OXTSFileSetContents (p_path, p_contents);
}

////////////////////////////////////////////////////////////////////////////////

extern "C" OXT_DLLEXPORT_DEF void
OXTFileExecDeleteFile (OXTStringRef p_path)
{
	(void)OXTSFileDelete (p_path);
}

extern "C" OXT_DLLEXPORT_DEF void
OXTFileExecCreateDirectory (OXTStringRef p_path)
{
	(void)OXTSFileCreateDirectory (p_path);
}

extern "C" OXT_DLLEXPORT_DEF void
OXTFileExecDeleteDirectory (OXTStringRef p_path)
{
	(void)OXTSFileDeleteDirectory (p_path);
}

extern "C" OXT_DLLEXPORT_DEF void
OXTFileExecGetDirectoryEntries (OXTStringRef p_path,
                               OXTProperListRef & r_entries)
{
	(void)OXTSFileGetDirectoryEntries (p_path, r_entries);
}

////////////////////////////////////////////////////////////////

extern "C" bool com_livecode_file_Initialize (void)
{
	return true;
}

extern "C" void com_livecode_file_Finalize (void)
{
}

////////////////////////////////////////////////////////////////
