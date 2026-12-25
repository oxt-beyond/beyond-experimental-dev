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
#include "mcio.h"

#include "param.h"
#include "mcerror.h"

#include "util.h"
#include "object.h"
#include "stack.h"
#include "osspec.h"

#include "globals.h"

#include <sys/timeb.h>
#include <iphlpapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdio.h>
#include <sys/stat.h>
#include <io.h>
#include <direct.h>
#include <float.h>
#undef GetCurrentTime


#include "system.h"
//#include "filesystem.h"

#include <fcntl.h>
#include <crtdbg.h>

#include "text.h"

////////////////////////////////////////////////////////////////////////////////

bool MCS_get_temporary_folder(MCStringRef &r_temp_folder)
{
	// MCS_get_temporay_folder is supposed to return an existing folder
	// which is not the case with MCsystem -> GetTemporaryFilename
//	  return MCsystem -> GetTemporaryFilename(r_temp_folder);
	WCHAR t_tmpdir[MAX_PATH];
	int32_t t_tmpdir_len = 0;
	t_tmpdir_len = GetTempPathW(MAX_PATH, t_tmpdir);

	MCAutoStringRef t_native_tmp, t_short_tmp;

	return (MCStringCreateWithWString(t_tmpdir, &t_native_tmp)
			&& MCsystem->PathFromNative(*t_native_tmp, &t_short_tmp)
			&& MCS_longfilepath(*t_short_tmp, r_temp_folder));
}

bool MCS_create_temporary_file(MCStringRef p_path_string, MCStringRef p_prefix_string, IO_handle &r_file, MCStringRef &r_name_string)
{
	bool t_success = true;
	
	GUID t_guid;
	WCHAR *t_guid_utf16 = NULL;
	
	IO_handle t_temp_handle = NULL;
	
	MCAutoStringRef t_temp_file;
	while (t_success && t_temp_handle == NULL)
	{
		CoCreateGuid(&t_guid);
		
		if (t_guid_utf16 != NULL)
		{
			CoTaskMemFree(t_guid_utf16);
			t_guid_utf16 = NULL;
		}

		t_success = S_OK == StringFromCLSID(t_guid, &t_guid_utf16);
		if (t_success)
		{
			char *t_guid_string = (char*)t_guid_utf16;
			uint32_t i;
			for (i = 0; t_guid_utf16[i] != '\0'; i++)
				t_guid_string[i] = t_guid_utf16[i] & 0xFF;
			t_guid_string[i] = '\0';
			t_success = MCStringFormat(&t_temp_file, "%@/%@%s", p_path_string, p_prefix_string, t_guid_string);
		}
		
		if (t_success)
		{
			t_temp_handle = MCsystem->OpenFile(*t_temp_file, (intenum_t)kMCOpenFileModeCreate, false);
			if (t_temp_handle == NULL)
				t_success = GetLastError() == ERROR_FILE_EXISTS;
		}
	}
	
	if (t_success)
	{
		r_file = t_temp_handle;
		r_name_string = t_temp_file.Take();
	}
	
	CoTaskMemFree(t_guid_utf16);
	return t_success;
}

bool MCSystemLockFile(MCSystemFileHandle *p_file, bool p_shared, bool p_wait)
{
	HANDLE t_fhandle;
	t_fhandle = p_file->GetFilePointer();

	bool t_success = true;

	if (!p_shared)
	{
		DWORD t_flags = 0;
	
		if (!p_shared)
			t_flags |= LOCKFILE_EXCLUSIVE_LOCK;
		if (!p_wait)
			t_flags |= LOCKFILE_FAIL_IMMEDIATELY;
	
		OVERLAPPED t_range;
		ZeroMemory(&t_range, sizeof(t_range));
		t_success = FALSE != LockFileEx(t_fhandle, t_flags, 0, MAXDWORD, MAXDWORD, &t_range);
	}
	
	return t_success;
}

// OXT-Beyond: a file that is open is not deleted on Windows (the session
// clean-up's DeleteFile fails while a request has the file open), so it
// always has its name (MCSessionOpenSession).
bool MCSystemFileIsLinked(MCSystemFileHandle *p_file)
{
	return true;
}

// OXT-Beyond: Windows has no file modes; a file takes the access list of the
// folder it is made in (the sessionSavePath).
void MCSystemMakeFilePrivate(MCSystemFileHandle *p_file)
{
}
