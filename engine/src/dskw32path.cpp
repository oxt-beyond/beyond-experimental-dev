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
   Seth Morrow (2026), Tom Perry (2026) and Emily-Elizabeth Howard (2026);
   its Git history and CHANGELOG.md say what changed. */

// The paths of Windows. (These were in dskw32.cpp.)

#include "prefix.h"

#include "globdefs.h"
#include "filedefs.h"
#include "osspec.h"

#include "dskw32path.h"

////////////////////////////////////////////////////////////////////////////////

// This function is used to modify paths so that lengths > MAX_PATH characters
// are supported. It does, however, disable parsing of . and .. as well as
// converting / to \ so these must be done before calling this
// OXT-Beyond: p_limit is the length from which Windows needs the other form
bool OXTWindowsPathToLongForm(OXTStringRef p_legacy, OXTStringRef &r_nt, uindex_t p_limit)
{
    // Don't do anything if it isn't necessary
    if (OXTStringGetLength(p_legacy) < p_limit)
    {
        r_nt = OXTValueRetain(p_legacy);
        return true;
    }

	// UNC and local paths are treated differently
	if (OXTStringGetCharAtIndex(p_legacy, 0) == '\\' && OXTStringGetCharAtIndex(p_legacy, 1) == '\\')
	{
		// Check that an explicit NT path isn't already being specified
		if (OXTStringGetCharAtIndex(p_legacy, 2) == '?'		// Legacy paths namespace
			|| OXTStringGetCharAtIndex(p_legacy, 2) == '.')	// Device paths namespace
		{
			r_nt = OXTValueRetain(p_legacy);
			return true;
		}
		
		// UNC path
		OXTAutoStringRef t_rest;
		return OXTStringCopySubstring(p_legacy, OXTRangeMakeMinMax(2, OXTStringGetLength(p_legacy)), &t_rest) &&
			OXTStringFormat(r_nt, "\\\\?\\UNC\\%@", *t_rest);
	}
	else
	{
		// Local path
		return OXTStringFormat(r_nt, "\\\\?\\%@", p_legacy);
	}
}

// This function strips the leading \\?\ or \\?\UNC\ from an NT-style path
bool OXTWindowsPathFromLongForm(OXTStringRef p_nt, OXTStringRef &r_legacy)
{
	// Check for the leading NT path characters
	if (OXTStringBeginsWithCString(p_nt, (const char_t*)"\\\\?\\UNC\\", kOXTStringOptionCompareCaseless))
	{
		OXTAutoStringRef t_rest;
		return OXTStringCopySubstring(p_nt, OXTRangeMakeMinMax(8, OXTStringGetLength(p_nt)), &t_rest) &&
			OXTStringFormat(r_legacy, "\\\\%@", *t_rest);
	}
	else if (OXTStringBeginsWithCString(p_nt, (const char_t*)"\\\\?\\", kOXTStringOptionCompareCaseless))
	{
		return OXTStringCopySubstring(p_nt, OXTRangeMakeMinMax(4, OXTStringGetLength(p_nt)), r_legacy);
	}
	else
	{
		// Not an NT-style path, no changes required.
		r_legacy = OXTValueRetain(p_nt);
		return true;
	}
}

bool OXTWindowsPathToDevice(OXTStringRef p_path, OXTStringRef &r_device_path)
{
	// Device paths are opened as "COM<n>:" where <n> is an integer
	if (OXTStringBeginsWithCString(p_path, (const char_t*)"COM", kOXTStringOptionCompareCaseless)
		&& OXTStringGetCharAtIndex(p_path, OXTStringGetLength(p_path) - 1) == ':')
	{
		// Serial ports live in the NT device namespace (but don't have a ':' suffix)
		OXTStringRef t_temp;
		return OXTStringCreateMutable(0, t_temp)
                && OXTStringAppend(t_temp, OXTSTR("\\\\.\\"))
                && OXTStringAppendSubstring(t_temp, p_path, OXTRangeMake(0, OXTStringGetLength(p_path) - 1))
                && OXTStringCopyAndRelease(t_temp, r_device_path);
	}
    else
        return OXTStringCopy(p_path, r_device_path);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTS_getcurdir_native(OXTStringRef& r_path)
{
	// NOTE:
	// Get/SetCurrentDirectory are not supported by Windows in multithreaded environments
	OXTAutoArray<unichar_t> t_buffer;

	// Retrieve the length of the current directory
	DWORD t_path_len = GetCurrentDirectoryW(0, NULL);
	if (!t_buffer.New(t_path_len))
		return false;

	DWORD t_result = GetCurrentDirectoryW(t_path_len, t_buffer.Ptr());
	if (t_result == 0 || t_result >= t_path_len)
	{
		// Something went wrong
		return false;
	}

	return OXTStringCreateWithChars(t_buffer.Ptr(), t_result, r_path);
}

bool OXTS_native_path_exists(OXTStringRef p_path, bool p_is_file)
{
	OXTAutoStringRefAsWString t_path_wstr;
	if (!t_path_wstr.Lock(p_path))
		return false;
	
	// MW-2010-10-22: [[ Bug 8259 ]] Use a proper Win32 API function - otherwise network shares don't work.
	DWORD t_attrs;
	t_attrs = GetFileAttributesW(*t_path_wstr);

	if (t_attrs == INVALID_FILE_ATTRIBUTES)
		return false;

	return p_is_file == ((t_attrs & FILE_ATTRIBUTE_DIRECTORY) == 0);
}

bool OXTS_path_exists(OXTStringRef p_path, bool p_is_file)
{
    // MW-2004-04-20: [[ Purify ]] If *newpath == 0 then we should return False
    if (OXTStringGetLength(p_path) == 0)
        return False;
    
    // MW-2008-01-15: [[ Bug 4981 ]] - It seems that stat will fail for checking
    //   a folder 'C:' and requires that it be 'C:\'
	// TODO: still necessary with GetFileAttributes instead of stat?
    /*if (OXTStringGetLength(p_path) == 2 && OXTStringGetCharAtIndex(p_path, 1) == ':')
    {
        OXTAutoStringRef t_drive_string;
        return OXTStringMutableCopy(p_path, &t_drive_string) &&
        OXTStringAppendChar(*t_drive_string, '\\') &&
        OXTS_native_path_exists(*t_drive_string, p_is_file);
    }*/
    
    // OK-2007-12-05 : Bug 5555, modified to allow paths with trailing backslashes on Windows.
	// TODO: still necessary with GetFileAttributes instead of stat?
    uindex_t t_path_len = OXTStringGetLength(p_path);
    unichar_t t_last_char = OXTStringGetCharAtIndex(p_path, t_path_len - 1);
    if ((t_last_char == '\\' || t_last_char == '/') &&
        !(t_path_len == 3 && OXTStringGetCharAtIndex(p_path, 1) == ':'))
    {
        OXTAutoStringRef t_trimmed_string;
        return OXTStringCopySubstring(p_path, OXTRangeMake(0, t_path_len - 1), &t_trimmed_string) &&
        OXTS_native_path_exists(*t_trimmed_string, p_is_file);
    }
    
    return OXTS_native_path_exists(p_path, p_is_file);
}

////////////////////////////////////////////////////////////////////////////////

bool OXTWindowsPathToNative(OXTStringRef p_path, OXTStringRef& r_native)
{
	if (OXTStringIsEmpty(p_path))
	{
		r_native = OXTValueRetain(kOXTEmptyString);
		return true;
	}

	// The / and \ characters in the path need to be swapped
	OXTAutoArray<unichar_t> t_swapped;
	if (!t_swapped.New(OXTStringGetLength(p_path)))
		return false;

	for (uindex_t i = 0; i < OXTStringGetLength(p_path); i++)
	{
		unichar_t t_char;
		t_char = OXTStringGetCharAtIndex(p_path, i);
		if (t_char == '/')
			t_swapped[i] = '\\';
		else if (t_char == '\\')
			t_swapped[i] = '/';
		else
			t_swapped[i] = t_char;
	}

	// Add the NT-style path prefix, if required
	OXTAutoStringRef t_swapped_str;
	return OXTStringCreateWithChars(t_swapped.Ptr(), t_swapped.Size(), &t_swapped_str) &&
		OXTWindowsPathToLongForm(*t_swapped_str, r_native);
}

bool OXTWindowsPathFromNative(OXTStringRef p_native, OXTStringRef& r_livecode_path)
{
	if (OXTStringIsEmpty(p_native))
	{
		r_livecode_path = OXTValueRetain(kOXTEmptyString);
		return true;
	}

	// Remove any NT-style path prefix
	OXTAutoStringRef t_legacy_path;
	if (!OXTWindowsPathFromLongForm(p_native, &t_legacy_path))
		return false;

	// The / and \ characters in the path need to be swapped
	OXTAutoArray<unichar_t> t_swapped;
	if (!t_swapped.New(OXTStringGetLength(*t_legacy_path)))
		return false;

	for (uindex_t i = 0; i < OXTStringGetLength(*t_legacy_path); i++)
	{
		unichar_t t_char;
		t_char = OXTStringGetCharAtIndex(*t_legacy_path, i);
		if (t_char == '/')
			t_swapped[i] = '\\';
		else if (t_char == '\\')
			t_swapped[i] = '/';
		else
			t_swapped[i] = t_char;
	}

	return OXTStringCreateWithChars(t_swapped.Ptr(), t_swapped.Size(), r_livecode_path);
}

static inline bool is_legal_drive(char p_char)
{
	return (p_char >= 'a' && p_char <= 'z') || (p_char >= 'A' && p_char <= 'Z');
}

bool OXTWindowsPathIsSerialPort(OXTStringRef p_path)
{
    // All serial port paths end with ":", and are at least 4 chars long
    uindex_t t_len = OXTStringGetLength(p_path);

    if (t_len < 4 || OXTStringGetCharAtIndex(p_path, t_len-1) != ':')
        return false;

    typedef struct
    {
        const char *m_prefix;
        bool m_numbered;
    } SerialPortInfo;

    SerialPortInfo serialPortNames[]=
    {
        {"COM", true},
        {"LPT", true},
        {"CON", false},
        {"PRN", false},
        {"AUX", false},
        {"NUL", false},
    };

    size_t t_size = sizeof(serialPortNames) / sizeof(serialPortNames[0]);
    for (size_t i=0; i<t_size; i++)
    {
        /* Must always begin with the correct prefix */
        if (!OXTStringBeginsWithCString(p_path, (const char_t*)serialPortNames[i].m_prefix, kOXTStringOptionCompareCaseless))
        {
            continue;
        }

        // If not numbered, then there should only be prefix + ":"
        // (and we already checked for the ":" earlier)
        if (!serialPortNames[i].m_numbered)
        {
            return t_len == 4;
        }

        /* Check for a numbered part, which must be non-empty */
        if (t_len <= 4)
        {
            return false;
        }

        for (uindex_t t_offset = 3; t_offset < t_len - 1; ++t_offset)
        {
            if (!isdigit(OXTStringGetCharAtIndex(p_path, t_offset)))
            {
                return false;
            }
        }
        return true;
    }
    return false;
}

bool OXTWindowsPathResolve(OXTStringRef p_path, OXTStringRef& r_resolved_path)
{
	if (OXTStringGetLength(p_path) == 0)
		return OXTS_getcurdir_native(r_resolved_path);

	OXTAutoStringRef t_canonised_path;
	bool t_success;
	t_success = true;

	// Taken from LiveCode 6.7's w32spec.cpp OXTS_get_canonical_path
	// The following rules are used to process paths on Windows:
	// - an absolute UNIX path is mapped to an absolute windows path using the drive of the CWD:
	// /foo/bar -> CWD-DRIVE:/foo/bar
	// - an absolute windows path is left as is:
	// //foo/bar -> //foo/bar
	// C:/foo/bar -> C:/foo/bar
	// - a relative path is prefixed by the CWD:
	// foo/bar -> CWD/foo/bar
	// Note: / and \ are treated the same, but not changed. 
	// Note: When adding a path separator \ is used in LiveCode 7.0
	// since we are suppose to have a native path as input for OXTSystem functions

	// We store the first chars in this static to make the if
	// statements more readable
	char_t t_first_chars[2];
    t_first_chars[0] = OXTStringGetNativeCharAtIndex(p_path, 0);
	t_first_chars[1] = OXTStringGetNativeCharAtIndex(p_path, 1);

	if ((t_first_chars[0] == '/' && t_first_chars[1] != '/')
			|| (t_first_chars[0] == '\\' && t_first_chars[1] != '\\'))
	{
		// path in root of current drive
		OXTAutoStringRef t_curdir;
		if (t_success)
			t_success = OXTS_getcurdir_native(&t_curdir);

		if (t_success)
		t_success = OXTStringFormat(&t_canonised_path, 
						"%c:%@", 
						OXTStringGetNativeCharAtIndex(*t_curdir, 0),
						p_path);
	}
	else if ((is_legal_drive(t_first_chars[0]) && t_first_chars[1] == ':')
			|| (t_first_chars[0] == '/' && t_first_chars[1] == '/')
			|| (t_first_chars[0] == '\\' && t_first_chars[1] == '\\'))
	{
		// absolute path
		t_canonised_path = p_path;
	}

	// PM-2016-03-15: [[ Bug 16300 ]] Detect correctly the case of a serial port path
	else if (OXTWindowsPathIsSerialPort(p_path))
	{
		t_canonised_path = p_path;
	}

	else
	{
		// relative to current folder
		OXTAutoStringRef t_curdir;
		t_success = OXTS_getcurdir_native(&t_curdir);

		if (t_success)
			t_success = OXTStringFormat(&t_canonised_path,
					   "%@\\%@",
					   *t_curdir,
					   p_path);
	}

	if (t_success)
		r_resolved_path = OXTValueRetain(*t_canonised_path);

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////
