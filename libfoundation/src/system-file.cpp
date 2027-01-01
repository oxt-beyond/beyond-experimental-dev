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

#define OXTS_FILE_CONVERT_PATH(path, native_path)	  \
	OXTAutoStringRef native_path##__auto; \
	OXTStringRef native_path; \
	do { if (!__OXTSFilePathToNative (path, & native_path##__auto)) \
			return false; \
		native_path = * native_path##__auto; \
	} while (0)

/* ================================================================
 * Error handling
 * ================================================================ */

bool
__OXTSFileThrowIOErrorWithErrno (OXTStringRef p_native_path,
                                OXTStringRef p_message,
                                int p_errno)
{
	OXTAutoStringRef t_description;
	OXTAutoNumberRef t_error_code;

	if (p_errno != 0)
	{
		OXTMust(OXTStringCreateWithCString (strerror (p_errno),
		                                   &t_description));
		OXTMust(OXTNumberCreateWithInteger (p_errno,
		                                   &t_error_code));
	}
	else
	{
		t_description = OXTSTR("Unknown error");
		t_error_code = kOXTZero;
	}

	OXTAutoStringRef t_path;
	if (!__OXTSFilePathFromNative (p_native_path, &t_path))
		return false;

	if (p_message)
	{
		return OXTErrorCreateAndThrowWithMessage (kOXTSFileIOErrorTypeInfo,
		                                         p_message,
		                                         "path", *t_path,
		                                         "description", *t_description,
		                                         "error_code", *t_error_code,
		                                         NULL);
	}
	else
	{
		return OXTErrorCreateAndThrow (kOXTSFileIOErrorTypeInfo,
		                              "path", *t_path,
		                              "description", *t_description,
		                              "error_code", *t_error_code,
		                              NULL);
	}
}

bool
__OXTSFileThrowReadErrorWithErrno (OXTStringRef p_native_path,
                                  int p_errno)
{
	return __OXTSFileThrowIOErrorWithErrno (p_native_path, OXTSTR("Failed to read from file '%{path}': %{description}"), p_errno);
}

bool
__OXTSFileThrowWriteErrorWithErrno (OXTStringRef p_native_path,
                                   int p_errno)
{
	return __OXTSFileThrowIOErrorWithErrno (p_native_path, OXTSTR("Failed to write to file '%{path}': %{description}"), p_errno);
}

bool
__OXTSFileThrowOpenErrorWithErrno (OXTStringRef p_native_path,
                                  int p_errno)
{
	return __OXTSFileThrowIOErrorWithErrno (p_native_path, OXTSTR("Failed to open file '%{path}': %{description}"), p_errno);
}

bool
__OXTSFileThrowInvalidPathError (OXTStringRef p_path)
{
	return OXTErrorCreateAndThrow (kOXTSFileInvalidPathErrorTypeInfo,
	                              "path", p_path,
	                              NULL);
}

/* ================================================================
 * Path manipulation
 * ================================================================ */

OXT_DLLEXPORT_DEF bool
OXTSFileGetCurrentDirectory (OXTStringRef & r_path)
{
	OXTAutoStringRef t_native_path;

	if (!__OXTSFileGetCurrentDirectory (&t_native_path))
		return false;

	if (!__OXTSFilePathFromNative(*t_native_path, r_path))
		return false;

	return true;
}

OXT_DLLEXPORT_DEF bool
OXTSFilePathIsAbsolute (OXTStringRef p_path)
{
	OXTS_FILE_CONVERT_PATH(p_path, t_native_path);
	return __OXTSFilePathIsAbsolute (t_native_path);
}

/* ================================================================
 * Whole-file IO
 * ================================================================ */

OXT_DLLEXPORT_DEF bool
OXTSFileGetContents (OXTStringRef p_path,
                    OXTDataRef & r_data)
{
	OXTS_FILE_CONVERT_PATH(p_path, t_native_path);
	return __OXTSFileGetContents (t_native_path, r_data);
}

OXT_DLLEXPORT_DEF bool
OXTSFileSetContents (OXTStringRef p_path,
                    OXTDataRef p_data)
{
	OXTS_FILE_CONVERT_PATH(p_path, t_native_path);
	return __OXTSFileSetContents (t_native_path, p_data);
}

/* ================================================================
 * File streams
 * ================================================================ */

OXT_DLLEXPORT_DEF bool
OXTSFileCreateStream (OXTStringRef p_path,
                     intenum_t p_mode,
                     OXTStreamRef & r_stream)
{
	OXTS_FILE_CONVERT_PATH(p_path, t_native_path);
	return __OXTSFileCreateStream (t_native_path, p_mode, r_stream);
}

/* ================================================================
 * File system operations
 * ================================================================ */

OXT_DLLEXPORT_DEF bool
OXTSFileDelete (OXTStringRef p_path)
{
	OXTS_FILE_CONVERT_PATH(p_path, t_native_path);
	return __OXTSFileDelete (t_native_path);
}

OXT_DLLEXPORT_DEF bool
OXTSFileCreateDirectory (OXTStringRef p_path)
{
	OXTS_FILE_CONVERT_PATH(p_path, t_native_path);
	return __OXTSFileCreateDirectory (t_native_path);
}

OXT_DLLEXPORT_DEF bool
OXTSFileDeleteDirectory (OXTStringRef p_path)
{
	OXTS_FILE_CONVERT_PATH(p_path, t_native_path);
	return __OXTSFileDeleteDirectory (t_native_path);
}

/* This callback function is used by OXTSFileGetDirectoryEntries() to
 * convert directory entries from system filename representation to
 * LiveCode's internal representation. */
static bool
OXTSFileGetDirectoryEntries_MapCallback (void *p_context,
                                        OXTValueRef p_native_path,
                                        OXTValueRef & r_path)
{
	OXTAssert (kOXTStringTypeInfo == OXTValueGetTypeInfo (p_native_path));
	OXTStringRef t_path;
	if (!__OXTSFilePathFromNative (static_cast<OXTStringRef>(p_native_path),
	                              t_path))
		return false;

	r_path = t_path;
	return true;
}

OXT_DLLEXPORT_DEF bool
OXTSFileGetDirectoryEntries (OXTStringRef p_path,
                            OXTProperListRef & r_entries)
{
	OXTS_FILE_CONVERT_PATH(p_path, t_native_path);

	OXTAutoProperListRef t_native_entries;
	if (!__OXTSFileGetDirectoryEntries (t_native_path, &t_native_entries))
		return false;

	/* Convert the returned directory entries to LiveCode path
	 * representation. */
	return OXTProperListMap (*t_native_entries,
	                        OXTSFileGetDirectoryEntries_MapCallback,
	                        r_entries,
	                        NULL);
}

OXT_DLLEXPORT_DEF bool
OXTSFileGetType (OXTStringRef p_path,
                bool p_follow_links,
                OXTSFileType & r_type)
{
	OXTS_FILE_CONVERT_PATH(p_path, t_native_path);
	bool t_success = true;

	if (t_success)
	{
		t_success = __OXTSFileGetType (t_native_path, p_follow_links, r_type);
	}

	if (t_success && r_type == kOXTSFileTypeUnsupported)
	{
		OXTLog ("%s: file '%@' has unrecognised type", __FUNCTION__, p_path);
	}

	return t_success;
}

/* ================================================================
 * Initialization
 * ================================================================ */

OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTSFileIOErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTSFileEndOfFileErrorTypeInfo;
OXT_DLLEXPORT_DEF OXTTypeInfoRef kOXTSFileInvalidPathErrorTypeInfo;

bool
__OXTSFileInitialize (void)
{
	/* Create error types */
	if (!OXTNamedErrorTypeInfoCreate(
	        OXTNAME("livecode.lang.FileIOError"),
			OXTNAME("file"),
	        OXTSTR("File input/output error for '%{path}': %{description}"),
	        kOXTSFileIOErrorTypeInfo))
		return false;

	if (!OXTNamedErrorTypeInfoCreate (
	        OXTNAME("livecode.lang.EndOfFileError"),
			OXTNAME("file"),
	        OXTSTR("End of file '%{path}'"),
	        kOXTSFileEndOfFileErrorTypeInfo))
		return false;

	if (!OXTNamedErrorTypeInfoCreate (
	        OXTNAME("livecode.lang.InvalidFilenameError"),
			OXTNAME("file"),
	        OXTSTR("No valid native path representation for path '%{path}'"),
	        kOXTSFileInvalidPathErrorTypeInfo))
		return false;

	return true;
}

void
__OXTSFileFinalize (void)
{
	OXTValueRelease (kOXTSFileInvalidPathErrorTypeInfo);
	OXTValueRelease (kOXTSFileEndOfFileErrorTypeInfo);
	OXTValueRelease (kOXTSFileIOErrorTypeInfo);
}
