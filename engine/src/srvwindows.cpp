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
#include "oxtio.h"

#include "param.h"
#include "oxterror.h"

#include "util.h"
#include "object.h"
#include "stack.h"
#include "osspec.h"
#include "scriptflow.h"
#include "engine-stop.h"
#include "srvdebug.h"
#include "srvmain.h"

#include "globals.h"

#include <sys/timeb.h>
#include <iphlpapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <signal.h>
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

bool OXTS_get_temporary_folder(OXTStringRef &r_temp_folder)
{
	// OXTS_get_temporay_folder is supposed to return an existing folder
	// which is not the case with OXTsystem -> GetTemporaryFilename
//	  return OXTsystem -> GetTemporaryFilename(r_temp_folder);
	WCHAR t_tmpdir[MAX_PATH];
	int32_t t_tmpdir_len = 0;
	t_tmpdir_len = GetTempPathW(MAX_PATH, t_tmpdir);

	OXTAutoStringRef t_native_tmp, t_short_tmp;

	return (OXTStringCreateWithWString(t_tmpdir, &t_native_tmp)
			&& OXTsystem->PathFromNative(*t_native_tmp, &t_short_tmp)
			&& OXTS_longfilepath(*t_short_tmp, r_temp_folder));
}

bool OXTS_create_temporary_file(OXTStringRef p_path_string, OXTStringRef p_prefix_string, IO_handle &r_file, OXTStringRef &r_name_string)
{
	bool t_success = true;
	
	GUID t_guid;
	WCHAR *t_guid_utf16 = NULL;
	
	IO_handle t_temp_handle = NULL;
	
	OXTAutoStringRef t_temp_file;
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
			t_success = OXTStringFormat(&t_temp_file, "%@/%@%s", p_path_string, p_prefix_string, t_guid_string);
		}
		
		if (t_success)
		{
			t_temp_handle = OXTsystem->OpenFile(*t_temp_file, (intenum_t)kOXTOpenFileModeCreate, false);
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

bool OXTSystemLockFile(OXTSystemFileHandle *p_file, bool p_shared, bool p_wait)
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
// always has its name (OXTSessionOpenSession).
bool OXTSystemFileIsLinked(OXTSystemFileHandle *p_file)
{
	return true;
}

// OXT-Beyond: Windows has no file modes; a file takes the access list of the
// folder it is made in (the sessionSavePath).
void OXTSystemMakeFilePrivate(OXTSystemFileHandle *p_file)
{
}

////////////////////////////////////////////////////////////////////////////////

// What ends the server, or asks it for something, comes as a signal

static void handle_signal(int p_signal)
{
	switch(p_signal)
	{
		case SIGTERM:
			fprintf(stderr, "livecode-server exited by request\n");
			OXTEngineQuit();
			OXTExitToTop::SetAsked(true);
			break;
		case SIGILL:
		case SIGSEGV:
		case SIGABRT:
			fprintf(stderr, "livecode-server exited due to fatal signal %d\n", p_signal);
			exit(-1);
			break;
		case SIGINT:
			// We received an interrupt so let the debugger (if present) handle it.
			OXTServerDebugInterrupt();
			break;
		case SIGFPE:
			errno = EDOM;
			break;
		default:
			break;
	}
}

void OXTServerCatchSignals(void)
{
	signal(SIGTERM, handle_signal);
	signal(SIGILL, handle_signal);
	signal(SIGSEGV, handle_signal);
	signal(SIGINT, handle_signal);
	signal(SIGABRT, handle_signal);
	signal(SIGFPE, handle_signal);
}

////////////////////////////////////////////////////////////////////////////////

// (Windows has no such function)
char *strndup(const char *s, size_t n)
{
	char *r;
	r = (char *)malloc(n + 1);
	if (r == nullptr)
		return nullptr;
	strncpy(r, s, n);
	r[n] = '\0';
	return r;
}
