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

#include "currentstacks.h"
#include "globals.h"
#include "mode.h"
#include "nomemory.h"
#include "oxtstring.h"
#include "stack.h"
#include "util.h"
#include "mode_installer.h"

#include "w32dc.h"

#include <psapi.h>

////////////////////////////////////////////////////////////////////////////////

typedef bool (*OXTSystemListProcessesCallback)(void *context, uint32_t id, OXTStringRef path, OXTStringRef description);
typedef bool (*OXTSystemListProcessModulesCallback)(void *context, OXTStringRef path);

////////////////////////////////////////////////////////////////////////////////

static bool WindowsGetModuleFileNameEx(HANDLE p_process, HMODULE p_module, OXTStringRef& r_path)
{
	bool t_success;
	t_success = true;

	// For some unfathomable reason, it is not possible find out how big a
	// buffer you might need for a module file name. Instead we loop until
	// we are sure we have the whole thing.
	OXTAutoArray<WCHAR> t_path;
	uint32_t t_path_length;
	t_path_length = 0;
	while(t_success)
	{
		t_path_length += 256;
		t_path . Delete();

		if (t_success)
			t_success = t_path . New(t_path_length);

		DWORD t_result;
		t_result = 0;
		if (t_success)
		{
			// If the buffer is too small, the result will equal the input
			// buffer size.
			t_result = GetModuleFileNameExW(p_process, p_module, t_path . Ptr(), t_path_length);
			if (t_result == 0)
				t_success = false;
			else if (t_result == t_path_length)
				continue;
		}

		if (t_success)
			break;
	}

	if (t_success)
		t_success = OXTStringCreateWithWString(t_path . Ptr(), r_path);

	return t_success;
}

static bool WindowsGetModuleDescription(OXTStringRef p_path, OXTStringRef& r_description)
{
    OXTAutoStringRefAsWString t_path;
	bool t_success;
	t_success = t_path.Lock(p_path);
    
	DWORD t_size;
	t_size = 0;
	if (t_success)
	{
		t_size = GetFileVersionInfoSizeW(*t_path, nil);
		if (t_size == 0)
			t_success = false;
	}

	OXTAutoMallocPointer<void> t_data;
	if (t_success)
		t_success = OXTMemoryAllocate(t_size, &t_data);

	if (t_success &&
		!GetFileVersionInfoW(*t_path, 0, t_size, *t_data))
		t_success = false;

	UINT t_desc_length;
	WCHAR *t_desc;
	t_desc_length = 0;
	t_desc = nil;
	if (t_success &&
		!VerQueryValueW(*t_data, L"\\StringFileInfo\\040904b0\\FileDescription", (void **)&t_desc, &t_desc_length))
		t_success = false;

    if (t_success)
        t_success = OXTStringCreateWithWString(t_desc, r_description);
    
    // Make sure a description gets set
    if (!t_success)
        r_description = OXTValueRetain(kOXTEmptyString);
    
	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemListProcesses(OXTSystemListProcessesCallback p_callback, void* p_context)
{
	bool t_success;
	t_success = true;

	OXTAutoArray<DWORD> t_process_ids;
	uint32_t t_process_count;
	t_process_count = 0;
	// (When there is no room left after them there may be more)
	while(t_success && t_process_count == t_process_ids . Size())
	{
		DWORD t_bytes_used;
		t_success = t_process_ids . Resize(t_process_ids . Size() + 1024) &&
			EnumProcesses(t_process_ids . Ptr(), t_process_ids . Size() * sizeof(DWORD), &t_bytes_used);
		if (t_success)
			t_process_count = t_bytes_used / sizeof(DWORD);
	}

	for(uint32_t i = 0; i < t_process_count && t_success; i++)
	{
		HANDLE t_process;
		t_process = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, t_process_ids . Ptr()[i]);
		if (t_process != NULL)
		{
			HMODULE t_module;
			DWORD t_bytes_used;
			if (EnumProcessModules(t_process, &t_module, sizeof(HMODULE), &t_bytes_used))
			{
				OXTAutoStringRef t_process_path;
				if (WindowsGetModuleFileNameEx(t_process, t_module, &t_process_path))
				{
					OXTAutoStringRef t_process_description;
					OXTOrTellIfNoMemory(WindowsGetModuleDescription(*t_process_path, &t_process_description));

					t_success = p_callback(p_context, t_process_ids . Ptr()[i], *t_process_path, *t_process_description);
				}
				else
					OXTOrTellIfNoMemory(false);
			}
			CloseHandle(t_process);
		}
	}

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemListProcessModules(uint32_t p_process_id, OXTSystemListProcessModulesCallback p_callback, void *p_context)
{
	bool t_success;
	t_success = true;

	HANDLE t_process;
	t_process = nil;
	if (t_success)
	{
		t_process = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, p_process_id);
		if (t_process == nil)
			t_success = false;
	}

	OXTAutoArray<HMODULE> t_modules;
	uint32_t t_module_count;
	t_module_count = 0;
	// (The system says how many there are, for which there can be no room yet)
	while(t_success && t_module_count >= t_modules . Size())
	{
		DWORD t_bytes_used;
		t_success = t_modules . Resize(t_modules . Size() + 1024) &&
			EnumProcessModules(t_process, t_modules . Ptr(), t_modules . Size() * sizeof(HMODULE), &t_bytes_used);
		if (t_success)
			t_module_count = t_bytes_used / sizeof(HMODULE);
	}

	for(uint32_t i = 0; i < t_module_count && t_success; i++)
	{
		OXTAutoStringRef t_module_path;
		if (WindowsGetModuleFileNameEx(t_process, t_modules . Ptr()[i], &t_module_path))
		{
			t_success = p_callback(p_context, *t_module_path);
		}
		else
			OXTOrTellIfNoMemory(false);
	}

	if (t_process != nil)
		CloseHandle(t_process);

	return t_success;
}

////////////////////////////////////////////////////////////////////////////////

bool OXTSystemCanDeleteKey(OXTStringRef p_key)
{
	HKEY t_key;
	if (OXTStringBeginsWithCString(p_key, (const char_t*)"HKCU\\", kOXTCompareCaseless))
		t_key = HKEY_CURRENT_USER;
	else if (OXTStringBeginsWithCString(p_key, (const char_t*)"HKCR\\", kOXTCompareCaseless))
		t_key = HKEY_CLASSES_ROOT;
	else if (OXTStringBeginsWithCString(p_key, (const char_t*)"HKLM\\", kOXTCompareCaseless))
		t_key = HKEY_LOCAL_MACHINE;
	else
		return false;

	HKEY t_subkey;
	t_subkey = nil;

    OXTAutoStringRefAsWString t_key_wstr;
    if (!t_key_wstr.Lock(p_key))
        return false;
    
	LONG t_result;
	t_result = RegOpenKeyExW(t_key, *t_key_wstr + 5, 0, DELETE, &t_subkey);

	if (t_result == ERROR_FILE_NOT_FOUND || t_subkey != nil)
	{
		RegCloseKey(t_subkey);
		return true;
	}

	return false;
}

bool OXTSystemCanDeleteFile(OXTStringRef p_file)
{
	OXTAutoStringRefAsWString t_file_wstr;
    if (!t_file_wstr.Lock(p_file))
        return false;
    
    HANDLE t_file;
	t_file = CreateFileW(*t_file_wstr, DELETE, 0, NULL, OPEN_EXISTING, 0, NULL);
	if (t_file != INVALID_HANDLE_VALUE)
	{
		CloseHandle(t_file);
		return true;
	}

	return false;
}

////////////////////////////////////////////////////////////////////////////////

// MM-2011-03-16: Added prototype but not yet implemented.
void OXTSystemRequestUserAttention(void)
{
}

void OXTSystemCancelRequestUserAttention(void)
{
}

// MM-2011-03-24: Extended the standard NOTIFYICONDATAA struct to include 
// extra fields for balloon title, icon and message.  These are (currently) ifdeffed out.
typedef struct _NOTIFYICONDATA500W {
    DWORD cbSize;
    HWND hWnd;
    UINT uID;
    UINT uFlags;
    UINT uCallbackMessage;
    HICON hIcon;
    WCHAR szTip[64];
    DWORD dwState;
    DWORD dwStateMask;
    WCHAR   szInfo[256];
    union {
        UINT  uTimeout;
        UINT  uVersion;  // used with NIM_SETVERSION, values 0, 3 and 4
    } DUMMYUNIONNAME;
    WCHAR   szInfoTitle[64];
    DWORD dwInfoFlags;
} NOTIFYICONDATA500W, *PNOTIFYICONDATA500W;

// As much of a text as there is room for in a notification, which is all zeros before
static void copy_for_notification(OXTStringRef p_text, WCHAR *r_text, size_t p_room)
{
	OXTAutoStringRefAsWString t_text;
	if (p_text != nil && OXTOrTellScript(t_text . Lock(p_text)))
		OXTMemoryCopy(r_text, *t_text, OXTMin(wcslen(*t_text), p_room - 1) * sizeof(WCHAR));
}

// MM-2011-03-24: Added.  Displays a balloon popup above the taskbar icon containing the given message and title.
void OXTSystemBalloonNotification(OXTStringRef p_title, OXTStringRef p_message)
{
	// Shell_NotifyIconA uses the cbSize of the struct passed to determine what fields have been set
	// allowing us to use the extended NOTIFYICONDATA500A struct with the extra fields for balloons.
	NOTIFYICONDATA500W t_nidata;
	OXTMemoryClear(&t_nidata, sizeof(NOTIFYICONDATA500W));
	t_nidata . cbSize = sizeof(NOTIFYICONDATA500W);

	// Fecth the window handle that we have bound the taskbar icon to.
	// Only one task bar icon has been created within this window hanlde, with ID 1.
	t_nidata . hWnd = ((OXTScreenDC *)OXTscreen) -> getinvisiblewindow();
	t_nidata . uID = 1;

	// The NIF_INFO flag determines that the popup should be a balloon rather than a tooltip.
	// The NIIF_INFO flag determines that the info (little i) icon should be used in the balloon.
	t_nidata . uFlags = NIF_INFO;
	t_nidata . dwInfoFlags = NIIF_INFO;

	// We can specify the title (appears in bold next to the icon) and the body of the balloon.
	copy_for_notification(p_title, t_nidata . szInfoTitle, 64);
	copy_for_notification(p_message, t_nidata . szInfo, 256);

	// Call with NIM_MODIFY to flag that we want to update an existing taskbar icon.
	Shell_NotifyIconW(NIM_MODIFY, (PNOTIFYICONDATAW) &t_nidata);
}

////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////

void OXTModeSetupCrashReporting(void)
{
}

////////////////////////////////////////////////////////////////////////////////

// The stack that starts causes a relaunch message, if it has a handler for it.
bool OXTModeHandleRelaunch(OXTStringRef &r_id)
{
	r_id = OXTValueRetain(OXTNameGetString(OXTDefaultStackGet() -> getname()));
	return OXTDefaultStackGet() -> handlesmessage(OXTM_relaunch);
}

////////////////////////////////////////////////////////////////////////////////

static void *OXTExecutableFindSection(const char *p_name)
{
	// The 'module handle' is nothing more than the base address of the PE image
	void *t_base;
	t_base = GetModuleHandle(NULL);

	// PE images start with a DOS_HEADER
	IMAGE_DOS_HEADER *t_dos_header;
	t_dos_header = (IMAGE_DOS_HEADER *)t_base;

	// The main (NT) header is located based on an offset in the DOS header
	IMAGE_NT_HEADERS *t_nt_headers;
	t_nt_headers = (IMAGE_NT_HEADERS *)((char *)t_base + t_dos_header -> e_lfanew);

	// The list of sections is after the 'OPTIONAL_HEADER', this macro computes
	// the address for us.
	IMAGE_SECTION_HEADER *t_sections;
	t_sections = IMAGE_FIRST_SECTION(t_nt_headers);

	// Now just loop through until we find the section we are looking for. Note
	// that the 'VirtualAddress' field is relative to ImageBase - hence the
	// adjustment.
	for(uint32_t i = 0; i < t_nt_headers -> FileHeader . NumberOfSections; i++)
		if (memcmp(t_sections[i] . Name, p_name, OXTU_min((unsigned)IMAGE_SIZEOF_SHORT_NAME, OXTCStringLength(p_name))) == 0)
			return (void *)(t_sections[i] . VirtualAddress + t_nt_headers -> OptionalHeader . ImageBase);

	// We didn't find the section - oh dear.
	return NULL;
}

// (Each section is referred to, so that an extra-clever optimising linker does not
// discard it)

#pragma section(".payload", read, discard)
__declspec(allocate(".payload")) volatile OXTCapsuleInfo OXTpayload = {};
#pragma section(".project", read, discard)
__declspec(allocate(".project")) volatile OXTCapsuleInfo OXTcapsule = {};

OXTCapsuleInfo *OXTInstallerFindProject(void)
{
#ifdef _DEBUG
	// The installer has started, and asks for its stacks first: an easy way to
	// attach VS to one, to debug startup.
	if (getenv("TEST_BREAK") != nil)
	{
		while(!IsDebuggerPresent())
			Sleep(50);
		Sleep(250);
		DebugBreak();
	}
#endif

	(void)OXTcapsule.size;
	return (OXTCapsuleInfo *)OXTExecutableFindSection(".project");
}

OXTCapsuleInfo *OXTInstallerFindPayloadSection(void)
{
	(void)OXTpayload.size;
	return (OXTCapsuleInfo *)OXTExecutableFindSection(".payload");
}

////////////////////////////////////////////////////////////////////////////////

static HANDLE s_payload_file = INVALID_HANDLE_VALUE;
static HANDLE s_payload_map = nil;
static void *s_payload_data = nil;

bool OXTInstallerMapPayload(const char *p_file_name, const void *&r_payload_data, uint32_t &r_payload_size)
{
	OXTInstallerUnmapPayload();

	s_payload_file = CreateFileA(p_file_name, GENERIC_READ, FILE_SHARE_READ, nil, OPEN_EXISTING, FILE_ATTRIBUTE_READONLY, nil);
	if (s_payload_file != INVALID_HANDLE_VALUE)
		s_payload_map = CreateFileMappingA(s_payload_file, nil, PAGE_READONLY, 0, 0, nil);
	if (s_payload_map != nil)
		s_payload_data = MapViewOfFile(s_payload_map, FILE_MAP_READ, 0, 0, 0);

	if (s_payload_data == nil)
	{
		OXTInstallerUnmapPayload();
		return false;
	}

	r_payload_data = s_payload_data;
	r_payload_size = GetFileSize(s_payload_file, nil);
	return true;
}

void OXTInstallerUnmapPayload(void)
{
	if (s_payload_data != nil)
		UnmapViewOfFile(s_payload_data);
	s_payload_data = nil;

	if (s_payload_map != nil)
		CloseHandle(s_payload_map);
	s_payload_map = nil;

	if (s_payload_file != INVALID_HANDLE_VALUE)
		CloseHandle(s_payload_file);
	s_payload_file = INVALID_HANDLE_VALUE;
}
