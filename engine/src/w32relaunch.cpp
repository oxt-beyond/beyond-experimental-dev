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
#include "dispatch.h"
#include "image.h"
#include "stack.h"
#include "card.h"
#include "field.h"
#include "stacklst.h"
#include "sellst.h"
#include "util.h"

#include "param.h"

#include "oxttheme.h"

#include "globals.h"
#include "scriptresult.h"
#include "currentstacks.h"
#include "startup.h"

#include "w32dc.h"
#include "dskw32.h"

#include <shobjidl.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <strsafe.h>

#ifdef FEATURE_RELAUNCH_SUPPORT

static HANDLE s_relaunch_pid_handle = NULL;
static OXTAutoMallocPointer<WCHAR> s_relaunch_pid_folder;
static OXTAutoMallocPointer<char> s_relaunch_pid_filename;

struct instance_t
{
	unsigned int id[8];
	unsigned int launch_time;
	DWORD process_id;
  HWND message_window;
	HANDLE process_handle;
};

struct message_t
{
	HWND window;
	DWORD id;
	void *data;
	unsigned int data_length;
	unsigned int timeout;
};

extern void md5_compute(const char *p_data, unsigned int p_length, void *p_buffer);

// The first p_length characters, which p_string has
static WCHAR *copy_start(const WCHAR *p_string, size_t p_length)
{
	WCHAR *t_result;
	t_result = (WCHAR *)malloc((p_length + 1) * sizeof(WCHAR));
	if (t_result == NULL)
		return NULL;
	memcpy(t_result, p_string, p_length * sizeof(WCHAR));
	t_result[p_length] = '\0';
	return t_result;
}

// The folder that the process is in, which is the one that it had before when this goes
class CurrentFolderKeeper
{
public:
	CurrentFolderKeeper(void)
	{
		DWORD t_length;
		t_length = GetCurrentDirectoryW(0, NULL);
		if (t_length != 0)
			m_folder . Reset((WCHAR *)malloc(t_length * sizeof(WCHAR)));
		if (m_folder && GetCurrentDirectoryW(t_length, *m_folder) == 0)
			m_folder . Reset();
	}

	~CurrentFolderKeeper(void)
	{
		if (m_folder)
			SetCurrentDirectoryW(*m_folder);
	}

	// Goes to another one. It stays here if it could not come back.
	bool Enter(const WCHAR *p_folder)
	{
		return m_folder && SetCurrentDirectoryW(p_folder) == TRUE;
	}

private:
	OXTAutoMallocPointer<WCHAR> m_folder;
};

// (Whether it worked is seen when the folder is used)
static void ensure_folder(const WCHAR *p_folder)
{
	CurrentFolderKeeper t_keeper;

	const WCHAR *t_separator;
	t_separator = p_folder;
	while(t_separator != NULL)
	{
		const WCHAR *t_segment_end;
		t_segment_end = wcschr(t_separator, '\\');

		OXTAutoMallocPointer<WCHAR> t_segment;
		if (t_segment_end != NULL)
		{
			t_segment . Reset(copy_start(t_separator, t_segment_end - t_separator + 1));
			t_separator = t_segment_end + 1;
		}
		else
		{
			t_segment . Reset(wcsdup(t_separator));
			t_separator = NULL;
		}

		if (!t_segment ||
			(!t_keeper . Enter(*t_segment) &&
			 (CreateDirectoryW(*t_segment, NULL) != TRUE || !t_keeper . Enter(*t_segment))))
			return;
	}
}

// The folder of the files that say which copies run, in Windows' special one. That is in the
// user's own folder, whose name has the letters of theirs.
static bool get_relaunch_folder(DWORD t_id, OXTAutoMallocPointer<WCHAR>& r_folder)
{
	static const WCHAR kFolder[] = L"\\._LiveCode_.";
	WCHAR t_path[MAX_PATH + sizeof(kFolder) / sizeof(WCHAR)];
	bool t_success;
	t_success = false;

	LPITEMIDLIST t_item_id_list;
	LPMALLOC t_malloc;
	SHGetMalloc(&t_malloc);
	if (SHGetSpecialFolderLocation(HWND_DESKTOP, t_id, &t_item_id_list) == 0)
	{
		t_success = SHGetPathFromIDListW(t_item_id_list, t_path) != FALSE;
		t_malloc -> Free(t_item_id_list);
	}
	t_malloc -> Release();

	if (!t_success || StringCchCatW(t_path, sizeof(t_path) / sizeof(WCHAR), kFolder) != S_OK)
		return false;

	r_folder . Reset(wcsdup(t_path));
	return bool(r_folder);
}

bool message_send_with_data(message_t *p_message, unsigned int *r_reply)
{
	COPYDATASTRUCT t_data;
	DWORD_PTR t_result;

	t_data . dwData = CWM_RELAUNCH;
	t_data . cbData = p_message -> data_length;
	t_data . lpData = p_message -> data;
	if (SendMessageTimeoutA(p_message -> window, WM_COPYDATA, (WPARAM)(((OXTScreenDC *)OXTscreen) -> getinvisiblewindow()), (LPARAM)&t_data, SMTO_BLOCK, p_message -> timeout, &t_result) == 0)
	{
		DWORD t_error;
		t_error = GetLastError();
		return false;
	}

	*r_reply = t_result;

	return true;
}

bool relaunch_get_current_instance(instance_t& r_instance, OXTStringRef p_id)
{
	WCHAR t_executable_path[4096];

	DWORD t_executable_path_length;
	t_executable_path_length = GetModuleFileNameW(NULL, t_executable_path, 4096);
	if (t_executable_path_length == 4096)
		return false;

	unsigned int t_file_id[4];
	unsigned int t_file_id_length = 0;

	HANDLE t_executable_file_handle;
	t_executable_file_handle = CreateFileW(t_executable_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (t_executable_file_handle != INVALID_HANDLE_VALUE)
	{
		BY_HANDLE_FILE_INFORMATION t_file_info;
		if (GetFileInformationByHandle(t_executable_file_handle, &t_file_info))
		{
			t_file_id[t_file_id_length++] = t_file_info . dwVolumeSerialNumber;
			t_file_id[t_file_id_length++] = t_file_info . nFileIndexHigh;
			t_file_id[t_file_id_length++] = t_file_info . nFileIndexLow;
		}

		CloseHandle(t_executable_file_handle);
	}
	
	if (t_file_id_length == 0)
	{
		md5_compute((const char *)t_executable_path, t_executable_path_length * sizeof(WCHAR), t_file_id);
		t_file_id_length = 4;
	}

	if (t_file_id_length == 3)
		t_file_id[t_file_id_length++] = 0;

	unsigned int t_stack_id[4];
	OXTAutoStringRefAsUTF8String t_id;
	if (!t_id . Lock(p_id))
		return false;
	md5_compute(*t_id, t_id . Size(), t_stack_id);

	unsigned int t_process_id;
	t_process_id = GetCurrentProcessId();

	memcpy(&r_instance . id[0], t_file_id, 16);
	memcpy(&r_instance . id[4], t_stack_id, 16);
	r_instance . process_id = t_process_id;
	// OXT-Beyond: in no-UI mode OXTscreen is a plain OXTUIDC, with no window
	r_instance . message_window = OXTscreen != NULL && OXTStartupHasUI() ? ((OXTScreenDC *)OXTscreen) -> getinvisiblewindow() : NULL;
	r_instance . launch_time = timeGetTime();
	r_instance . process_handle = NULL;

	return true;
}

void relaunch_end_instance(void)
{
	if (s_relaunch_pid_handle != NULL)
	{
		CloseHandle(s_relaunch_pid_handle);
		s_relaunch_pid_handle = NULL;

		CurrentFolderKeeper t_keeper;
		if (t_keeper . Enter(*s_relaunch_pid_folder))
			DeleteFileA(*s_relaunch_pid_filename);

		s_relaunch_pid_folder . Reset();
		s_relaunch_pid_filename . Reset();
	}
}

bool relaunch_begin_instance(const WCHAR *p_instance_folder, const instance_t& p_current_instance)
{
	bool t_error;
	t_error = false;

	CurrentFolderKeeper t_keeper;
	t_error = !t_keeper . Enter(p_instance_folder);

	char t_pid_file[128];
	if (!t_error)
	{
		snprintf(t_pid_file, sizeof(t_pid_file), "._%08x%08x%08x%08x%08x%08x%08x%08x_%08x.pid",
		  									p_current_instance . id[0], p_current_instance . id[1], p_current_instance . id[2], p_current_instance . id[3],
			  								p_current_instance . id[4], p_current_instance . id[5], p_current_instance . id[6], p_current_instance . id[7],
				  							p_current_instance . process_id);

  	s_relaunch_pid_handle = CreateFileA(t_pid_file, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_HIDDEN, NULL);
	  t_error = (s_relaunch_pid_handle == INVALID_HANDLE_VALUE);
	}
	
	if (!t_error)
	{
		DWORD t_written;
		if (!WriteFile(s_relaunch_pid_handle, &p_current_instance, sizeof(instance_t), &t_written, NULL))
			t_written = 0;

		t_error = (t_written != sizeof(instance_t));
	}

	if (!t_error)
	{
		s_relaunch_pid_folder . Reset(wcsdup(p_instance_folder));
		s_relaunch_pid_filename . Reset(strdup(t_pid_file));
		t_error = !s_relaunch_pid_folder || !s_relaunch_pid_filename;
	}

	if (!t_error)
		atexit(relaunch_end_instance);
	else if (s_relaunch_pid_handle != NULL)
	{
		if (s_relaunch_pid_handle != INVALID_HANDLE_VALUE)
			CloseHandle(s_relaunch_pid_handle);
		s_relaunch_pid_handle = NULL;
	}

	return !t_error;
}

// Return a list of the current instances matching p_current_instance in the given instance folder.
// Each has the handle of its process, which the caller closes, also when this returns false.
bool relaunch_list_instances(const WCHAR *p_instance_folder, const instance_t& p_current_instance, OXTAutoArray<instance_t>& r_instances)
{
	CurrentFolderKeeper t_keeper;
	if (!t_keeper . Enter(p_instance_folder))
		return false;

	char t_find_pattern[128];
	snprintf(t_find_pattern, sizeof(t_find_pattern), "._%08x%08x%08x%08x%08x%08x%08x%08x_????????.pid",
													p_current_instance . id[0], p_current_instance . id[1], p_current_instance . id[2], p_current_instance . id[3],
													p_current_instance . id[4], p_current_instance . id[5], p_current_instance . id[6], p_current_instance . id[7]);

	HANDLE t_find_handle;
	WIN32_FIND_DATAA t_find_data;
	t_find_handle = FindFirstFileA(t_find_pattern, &t_find_data);
	if (t_find_handle != INVALID_HANDLE_VALUE)
	{
		do
		{
			HANDLE t_file_handle;
			t_file_handle = CreateFileA(t_find_data . cFileName, GENERIC_READ, FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

			if (t_file_handle == INVALID_HANDLE_VALUE)
			{
				DWORD t_error;
				t_error = GetLastError();
				continue;
			}

			instance_t t_instance;
			DWORD t_read;
			if (!ReadFile(t_file_handle, &t_instance, sizeof(instance_t), &t_read, NULL))
				t_read = 0;

			CloseHandle(t_file_handle);

			if (t_read != sizeof(instance_t))
				continue;

			if (DeleteFileA(t_find_data . cFileName))
				continue;

			HANDLE t_process_handle;
			t_process_handle = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, t_instance . process_id);
			if (t_process_handle == NULL)
				continue;

			t_instance . process_handle = t_process_handle;

			if (!r_instances . Push(t_instance))
			{
				CloseHandle(t_process_handle);
				break;
			}
		}
		while(FindNextFileA(t_find_handle, &t_find_data));
		FindClose(t_find_handle);
	}

	return true;
}

bool relaunch_startup(OXTStringRef p_stack_name)
{
	bool t_error;
	t_error = false;

	bool t_exit;
	t_exit = false;

	OXTAutoMallocPointer<WCHAR> t_relaunch_folder;
	if (get_relaunch_folder(CSIDL_LOCAL_APPDATA, t_relaunch_folder) ||
		get_relaunch_folder(CSIDL_APPDATA, t_relaunch_folder))
		ensure_folder(*t_relaunch_folder);
	else
		t_error = true;

	instance_t t_current_instance;
	if (!t_error)
		t_error = !relaunch_get_current_instance(t_current_instance, p_stack_name);

	OXTAutoArray<instance_t> t_existing_instances;
	if (!t_error)
		t_error = !relaunch_list_instances(*t_relaunch_folder, t_current_instance, t_existing_instances);

	OXTAutoStringRefAsLPWSTR t_cmdline_wstr;
	if (!t_error)
		t_error = !t_cmdline_wstr.Lock(OXTWindowsGetCommandLine());

	if (!t_error)
	{
		for(uindex_t t_instance = 0; t_instance < t_existing_instances . Size(); ++t_instance)
		{
			message_t t_message;
			t_message . window = t_existing_instances[t_instance] . message_window;
			t_message . id = CWM_RELAUNCH;
			t_message . data = *t_cmdline_wstr;
			// SN-2014-11-19: [[ Bug 14058 ]] We pass the number of bytes, not the numbers of wchars 
			t_message . data_length = OXTStringGetLength(OXTWindowsGetCommandLine()) * 2;
			t_message . timeout = 1 << 30;

			unsigned int t_reply;
			if (message_send_with_data(&t_message, &t_reply))
				if (t_reply != 0)
				{
					HWND t_window = (HWND)(uintptr_t)t_reply;
					if (t_window != HWND_BOTTOM && IsWindowVisible(t_window))
						SetForegroundWindow(t_window);
					t_exit = true;
					break;
				}
		}

		if (!t_exit)
			t_error = relaunch_begin_instance(*t_relaunch_folder, t_current_instance);
	}

	for(uindex_t t_index = 0; t_index < t_existing_instances . Size(); t_index++)
		CloseHandle(t_existing_instances[t_index] . process_handle);

	return t_exit && !t_error;
}

// The other end: what the copy that runs already does with the command line of the new
// one, which its home stack gets as the parameters of "relaunch". It gives the window
// that the new one is to bring to the front before it ends, or 0 to let it run.
LRESULT relaunch_receive(const COPYDATASTRUCT *p_data)
{
	LRESULT t_result;
	t_result = 0;
	if (p_data -> dwData == CWM_RELAUNCH)
	{
		OXTScriptResultClear();

		OXTAutoCustomPointer<OXTParameter, OXTEngineFreeScriptParameters> t_parameters;
		OXTParameter *t_current_parameter = NULL;

		// (It is as large as the other program says, and need not be a text)
		OXTAutoStringRef t_cmdline;
		if (!OXTStringCreateWithBytes((const byte_t*)p_data -> lpData, p_data -> cbData, kOXTStringEncodingUTF16, false, &t_cmdline) ||
			!t_cmdline . MakeMutable() ||
			!OXTStringFindAndReplaceChar(*t_cmdline, '\\', '/', kOXTStringOptionCompareExact))
			return 0;

		uindex_t sptr = 0;
		unichar_t t_char;
		while((t_char = OXTStringGetCharAtIndex(*t_cmdline, sptr)) != '\0')
		{
			uindex_t t_argument;
			int t_argument_length;

			while (iswspace(t_char))
				t_char = OXTStringGetCharAtIndex(*t_cmdline, ++sptr);

			t_argument_length = 0;
			if (t_char == '"')
			{
				t_argument = ++sptr;
				while ((t_char = OXTStringGetCharAtIndex(*t_cmdline, sptr)) != '\0'
					&& t_char != '"')
				{
					sptr++;
					t_argument_length += 1;
				}
			}
			else
			{
				t_argument = sptr;
				// SN-2014-11-19: [[ Bug 14058 ]] We consider the characters which are NOT a space
				while (t_char != '\0' && !iswspace(t_char))
				{
					t_char = OXTStringGetCharAtIndex(*t_cmdline, ++sptr);
					t_argument_length += 1;
				}
			}

			if (t_argument_length != 0)
			{
				OXTParameter *t_parameter;
				OXTAutoStringRef t_param;
				if (!OXTStringCopySubstring(*t_cmdline, OXTRangeMake(t_argument, t_argument_length), &t_param))
					return 0;
				t_parameter = new (nothrow) OXTParameter;
				if (t_parameter == NULL)
					return 0;
				t_parameter -> setvalueref_argument(*t_param);
				if (t_current_parameter == NULL)
					&t_parameters = t_parameter;
				else
					t_current_parameter -> setnext(t_parameter);
				t_current_parameter = t_parameter;
			}

			if (t_char != '\0')
				t_char = OXTStringGetCharAtIndex(*t_cmdline, ++sptr);
		}

		if (OXTdispatcher -> gethome() -> message(OXTM_relaunch, *t_parameters, False, True) != ES_NORMAL)
			t_result = 0;
		else
		{
			OXTExecContext ctxt(nil, nil, nil);
			// (A result that is no text, such as an array, is another one than "background")
			OXTAutoValueRef t_value;
			OXTAutoStringRef t_string;
			if (OXTScriptResultCopy(&t_value) &&
				ctxt . ConvertToString(*t_value, &t_string) &&
				OXTStringIsEqualToCString(*t_string, "background", kOXTCompareCaseless))
				t_result = (LRESULT)HWND_BOTTOM;
			else
				t_result = OXTDefaultStackGet() -> getwindow() == NULL ? (LRESULT)HWND_BOTTOM : (LRESULT)(OXTDefaultStackGet() -> getwindow() -> handle . window);
		}

		OXTScriptResultClear();
	}

	return t_result;
}

#endif
