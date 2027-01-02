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
#include "parsedef.h"
#include "filedefs.h"
#include "objdefs.h"
#include "oxtio.h"


#include "oxterror.h"
#include "ans.h"
#include "stack.h"
#include "stacklst.h"
#include "dispatch.h"
#include "globals.h"
#include "inputstate.h"
#include "util.h"
#include "mode.h"
#include "osspec.h"

#include "meta.h"

#include "w32text.h"

#include "malloc.h"
#include "nomemory.h"

// We need the Vista versions of the shell headers
#undef NTDDI_VERSION
#define NTDDI_VERSION NTDDI_VISTA
#include <shobjidl.h>
#include <shlobj.h>
#include <shlwapi.h>


extern bool OXTStringsSplit(OXTStringRef p_string, codepoint_t p_separator, OXTStringRef*&r_strings, uindex_t& r_count);

// The kinds of file as the dialog wants them: a name and its extensions for each, and a null
// after every one of these
static bool getfilter(OXTStringRef p_filter, OXTStringRef &r_filter)
{
	if (p_filter != nil && !OXTStringIsEmpty(p_filter))
	{
		// SN-2014-10-29: [[ Bug 13850 ]] Remove the static variable - t_filterstring::m_value was not set to NULL
		//  and triggered OXTAssert(false).
		OXTAutoStringRef t_filterstring;

		if (!OXTStringMutableCopy(p_filter, &t_filterstring))
			return false;
		
		uindex_t t_offset;

		if (!OXTStringFirstIndexOfChar(*t_filterstring, '\n', 0, kOXTStringOptionCompareExact, t_offset) &&
				!OXTStringFirstIndexOfChar(*t_filterstring, ',', 0, kOXTStringOptionCompareExact, t_offset))
		{
			if (!OXTStringAppendChar(*t_filterstring, '\0') ||
				!OXTStringAppend(*t_filterstring, p_filter))
				return false;
		}

		return OXTStringAppendChar(*t_filterstring, '\0') &&
			OXTStringFindAndReplaceChar(*t_filterstring, '\n', '\0', kOXTStringOptionCompareExact) &&
			OXTStringFindAndReplaceChar(*t_filterstring, ',', '\0', kOXTStringOptionCompareExact) &&
			OXTStringCopy(*t_filterstring, r_filter);
	}

	return OXTStringCreateWithNativeChars((const char_t *)"All Files (*.*)\0*.*\0", 20, r_filter);
}

static void waitonbutton()
{
	int key = GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON;
	if (GetAsyncKeyState(key) & 0x8000)
	{ // double clicked
		MSG msg;
		while (GetAsyncKeyState(key) & 0x8000)
			PeekMessageW(&msg, NULL, WM_MOUSEFIRST, WM_MOUSELAST, PM_REMOVE);
		// pull extra mouseUp out of queue
		while (PeekMessageW(&msg, NULL, WM_MOUSEFIRST, WM_MOUSELAST, PM_REMOVE))
			;
	}
	// SMR 1880 clear shift/control state
	OXTInputSetModifiers(OXTscreen->querymods());
}

static OXTAutoArray<unichar_t> s_chosen_folder;
static OXTAutoArray<unichar_t> s_chosen_files;

// What the dialog says of the choice, with the null at its end. Where there is no memory for it
// nothing is left of it, and build_paths fails
static void remember_choice(HWND p_dialog, UINT p_message, OXTAutoArray<unichar_t>& x_choice)
{
	// (an error is a number of 32 bits below 0)
	int t_length;
	t_length = (int)SendMessageW(p_dialog, p_message, (WPARAM)0, (LPARAM)NULL);
	if (t_length < 0)
		return;

	x_choice.Delete();
	if (x_choice.New((uindex_t)t_length))
		SendMessageW(p_dialog, p_message, (WPARAM)t_length, (LPARAM)x_choice.Ptr());
}

static UINT_PTR CALLBACK open_dialog_hook(HWND p_dialog, UINT p_message, WPARAM p_wparam, LPARAM p_lparam)
{	
	if (p_message != WM_NOTIFY)
		return 0;

	switch(((OFNOTIFYW *)p_lparam) -> hdr . code)
	{
		case CDN_FILEOK:
		case CDN_SELCHANGE:
			remember_choice(GetParent(p_dialog), CDM_GETSPEC, s_chosen_files);
			remember_choice(GetParent(p_dialog), CDM_GETFOLDERPATH, s_chosen_folder);
		break;

		default:
		break;
	}

	return 0;
}

// MW-2008-03-18: [[ Bug 3300 ]] Make sure that if a file has a full path we dont' prepend
//   the selected folder.
// MW-2008-03-18: [[ Bug 6116 ]] Make sure that we don't add an extra slash if there's already
//   one at the end of the folder path.
static bool build_path(OXTStringRef p_folder, OXTStringRef p_file, OXTStringRef x_path)
{
	OXTAutoStringRef t_engine_path;
	if (!OXTS_pathfromnative(p_file, &t_engine_path))
		return false;

	// Check for absolute paths
	bool t_use_folder;
	if (OXTStringIsEmpty(p_folder)
		|| (OXTStringGetLength(*t_engine_path) > 1 && OXTStringGetCharAtIndex(*t_engine_path, 1) == ':')
		|| (OXTStringGetLength(*t_engine_path) > 2 && OXTStringGetCharAtIndex(*t_engine_path, 0) == '/' && OXTStringGetCharAtIndex(*t_engine_path, 1) == '/'))
	{
		t_use_folder = false;
	}
	else
	{
		t_use_folder = true;
	}

	if (t_use_folder)
	{
		// Add the folder and a separator, if required
		if (!OXTStringAppend(x_path, p_folder))
			return false;
		if (OXTStringGetCharAtIndex(p_folder, OXTStringGetLength(p_folder) - 1) != '/' &&
			!OXTStringAppendChar(x_path, '/'))
			return false;
	}

	return OXTStringAppend(x_path, *t_engine_path);
}

static bool build_paths(OXTStringRef &r_path)
{
	OXTAutoStringRef t_native_path, t_std_path, t_files, t_path;

	// (Does this ever actually receive a quoted path, or several of them? They are taken as
	// one)
	bool t_success;
	t_success = s_chosen_folder.Size() > 0 && s_chosen_files.Size() > 0 &&
		OXTStringCreateWithChars(s_chosen_folder.Ptr(), s_chosen_folder.Size()-1, &t_native_path) &&
		OXTS_pathfromnative(*t_native_path, &t_std_path) &&
		OXTStringCreateWithChars(s_chosen_files.Ptr(), s_chosen_files.Size()-1, &t_files) &&
		OXTStringCreateMutable(0, &t_path) &&
		build_path(*t_std_path, *t_files, *t_path) &&
		OXTStringCopy(*t_path, r_path);

	s_chosen_files.Delete();
	s_chosen_folder.Delete();

	return t_success;
}

// Each path has a line of its own
static HRESULT append_shellitem_path_and_release(IShellItem *p_item, bool p_first, OXTStringRef x_string)
{
	HRESULT t_hresult;
	t_hresult = S_OK;

	bool t_succeeded;
	t_succeeded = true;

	WCHAR *t_filename;
	t_filename = NULL;
	if (t_succeeded)
	{
		t_hresult = p_item -> GetDisplayName(SIGDN_FILESYSPATH, &t_filename);
		t_succeeded = SUCCEEDED(t_hresult);
	}
	
	if (t_succeeded)
	{
		OXTAutoStringRef t_rev_filename;
		OXTAutoStringRef t_native_filename;
		
		if (!OXTStringCreateWithChars(t_filename, lstrlenW(t_filename), &t_native_filename) ||
			!OXTS_pathfromnative(*t_native_filename, &t_rev_filename) ||
			!OXTStringAppendFormat(x_string, p_first ? "%@" : "\n%@", *t_rev_filename))
			t_hresult = E_OUTOFMEMORY;
	}

	if (t_filename != NULL)
		CoTaskMemFree(t_filename);

	if (p_item != NULL)
		p_item -> Release();

	return t_hresult;
}

static void measure_filter(OXTStringRef p_filter, uint4& r_length, uint4& r_count)
{
	uint4 t_count;
	t_count = 0;

	uint4 t_length;
	t_length = 0;

	uindex_t t_offset;
	t_offset = 0;
	do
	{
		t_count += 1;

		while(OXTStringGetCharAtIndex(p_filter, t_offset) != '\0')
			t_offset++, t_length++;

		t_offset++;
		t_length++;
	}
	while(OXTStringGetCharAtIndex(p_filter, t_offset) != '\0');

	r_length = t_length + 1;
	r_count = (t_count + 1) / 2;
}

static bool filter_to_spec(const wchar_t *p_filter, uint4 p_filter_count, OXTAutoArray<COMDLG_FILTERSPEC>& r_types)
{
	if (!r_types . New(p_filter_count))
		return false;

	uint4 t_count;
	t_count = 0;

	const wchar_t *t_filter;
	t_filter = p_filter;

	do
	{
		if ((t_count % 2) == 0)
			r_types[t_count / 2] . pszName = t_filter;
		else
			r_types[t_count / 2] . pszSpec = t_filter;

		while(*t_filter != L'\0')
			t_filter++;

		t_filter++;
		t_count += 1;
	}
	while(*t_filter != L'\0');

	return true;
}

// In the case of a save dialog <p_initial> is one of:
//     <folder>/<file>
//     <folder>[/]
//     <file>
//
// In the case of an open dialog <p_initial> is a folder
//

// SN-2015-03-13: [[ Bug 14611 ]] Update funtion to StringRefs
bool OXTU_w32path2std(OXTStringRef p_path, OXTStringRef &r_std_path)
{
	OXTAutoStringRef t_std_path;

	if (!OXTStringMutableCopy(p_path, &t_std_path))
		return false;

	if (!OXTStringFindAndReplaceChar(*t_std_path, '\\', '/', kOXTStringOptionCompareExact))
		return false;

	return OXTStringCopy(*t_std_path, r_std_path);
}

// Where there is no memory for something that a dialog needs, or for what was chosen, the script
// gets an error
static int no_memory_for_dialog(void)
{
	OXTNoMemoryTellScript();
	return ERROR_OUTOFMEMORY;
}

static int OXTA_do_file_dialog(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef p_filter, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result)
{
	int t_result = 0;

	OXTAutoStringRef t_initial_file;
	OXTAutoStringRef t_initial_folder;
    OXTAutoStringRef t_initial_native_folder;

	if (p_initial != nil && !OXTStringIsEmpty(p_initial))
	{
		OXTAutoStringRef t_fixed_path;
		OXTAutoStringRef t_std_path;

		// SN-2015-03-13: [[ Bug 14611 ]] Reinstate former behaviour, that is to 
		//  fix backslash-delimited paths
		if (!OXTU_w32path2std(p_initial, &t_std_path))
			return no_memory_for_dialog();

		if (!OXTU_fix_path(*t_std_path, &t_fixed_path))
			return no_memory_for_dialog();

		if (OXTS_exists(*t_fixed_path, False))
			t_initial_folder = *t_fixed_path;
		else if ((p_options & OXTA_OPTION_SAVE_DIALOG) != 0)
		{
			uindex_t t_last_slash;
			if (!OXTStringLastIndexOfChar(*t_fixed_path, '/', UINDEX_MAX, kOXTStringOptionCompareExact, t_last_slash))
			{
				if (OXTStringGetLength(*t_fixed_path) != 0)
					t_initial_file = *t_fixed_path;
			}
			else
			{
				if (t_last_slash < OXTStringGetLength(*t_fixed_path) - 1 &&
					!OXTStringCopySubstring(*t_fixed_path, OXTRangeMakeMinMax(t_last_slash + 1, OXTStringGetLength(*t_fixed_path)), &t_initial_file))
					return no_memory_for_dialog();

				OXTAutoStringRef t_folder_split;
				// SN-2014-10-29: [[ Bug 13850 ]] The length is t_last_slash, not t_last_slash - 1
				if (!OXTStringCopySubstring(*t_fixed_path, OXTRangeMake(0, t_last_slash), &t_folder_split))
					return no_memory_for_dialog();
				if (OXTS_exists(*t_folder_split, False))
					t_initial_folder = *t_folder_split;
			}
		}
		else
		{
			uindex_t t_last_slash;

			if (OXTStringLastIndexOfChar(*t_fixed_path, '/', UINDEX_MAX, kOXTStringOptionCompareExact, t_last_slash))
			{
				OXTAutoStringRef t_folder_split;
				// SN-2014-10-29: [[ Bug 13850 ]] The length is t_last_slash, not t_last_slash - 1
				if (!OXTStringCopySubstring(*t_fixed_path, OXTRangeMake(0, t_last_slash), &t_folder_split))
					return no_memory_for_dialog();
				
				if (OXTS_exists(*t_folder_split, False))
					t_initial_folder = *t_folder_split;
			}
		}
        
        // (Without a folder, as when the current one has gone, the system has the dialog start
        // where it wants)
        OXTAutoStringRef t_resolved_folder;
        OXTOrTellIfNoMemory(OXTS_resolvepath(*t_initial_folder != nil ? *t_initial_folder : kOXTEmptyString, &t_resolved_folder) &&
                            OXTS_pathtonative(*t_resolved_folder, &t_initial_native_folder));
	}

	OXTAutoStringRefAsWString t_initial_folder_wstr;
	OXTAutoStringRefAsWString t_initial_file_wstr;
	OXTAutoStringRefAsWString t_filter_wstr;
	OXTAutoStringRefAsWString t_prompt_wstr;
	if ((*t_initial_native_folder != nil && !t_initial_folder_wstr.Lock(*t_initial_native_folder)) ||
		(*t_initial_file != nil && !t_initial_file_wstr.Lock(*t_initial_file)) ||
		!t_filter_wstr.Lock(p_filter) ||
		!t_prompt_wstr.Lock(p_prompt))
		return no_memory_for_dialog();

	Window t_window;
	t_window = OXTModeGetParentWindow();

	OXTAutoStringRef t_value;
	bool t_succeeded;
	int t_filter_index;

	if (OXTOSVersionGetCurrent() >= OXTOSVersionMake(6,0,0))
	{
		IFileSaveDialog *t_file_save_dialog;
		IFileOpenDialog *t_file_open_dialog;
		IFileDialog *t_file_dialog;

		t_file_dialog = NULL;

		HRESULT t_hresult;

		if ((p_options & OXTA_OPTION_SAVE_DIALOG) == 0)
		{
			t_hresult = CoCreateInstance(CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, __uuidof(IFileOpenDialog), (LPVOID *)&t_file_open_dialog);
			t_succeeded = SUCCEEDED(t_hresult);

			t_file_dialog = t_file_open_dialog;
		}
		else
		{
			t_hresult = CoCreateInstance(CLSID_FileSaveDialog, NULL, CLSCTX_INPROC_SERVER, __uuidof(IFileSaveDialog), (LPVOID *)&t_file_save_dialog);
			t_succeeded = SUCCEEDED(t_hresult);

			t_file_dialog = t_file_save_dialog;
		}

		if (t_succeeded)
		{
			DWORD t_options;

			t_options = FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR | FOS_PATHMUSTEXIST;
			if (p_options & OXTA_OPTION_PLURAL)
				t_options |= FOS_ALLOWMULTISELECT;
			if (p_options & OXTA_OPTION_SAVE_DIALOG)
				t_options |= FOS_OVERWRITEPROMPT;
			if (p_options & OXTA_OPTION_FOLDER_DIALOG)
				t_options |= FOS_PICKFOLDERS;
			else
				t_options |= FOS_FILEMUSTEXIST;

			t_hresult = t_file_dialog -> SetOptions(t_options);
			t_succeeded = SUCCEEDED(t_hresult);
		}

		if (t_succeeded && *t_initial_native_folder != NULL)
		{
			IShellItem *t_initial_folder_shellitem;
			t_initial_folder_shellitem = NULL;

			t_hresult = SHCreateItemFromParsingName(*t_initial_folder_wstr, NULL, __uuidof(IShellItem), (LPVOID *)&t_initial_folder_shellitem);
			if (SUCCEEDED(t_hresult))
				t_file_dialog -> SetFolder(t_initial_folder_shellitem);
			if (t_initial_folder_shellitem != NULL)
				t_initial_folder_shellitem -> Release();
			// The initial folder is only a starting point: a folder that has
			// gone (a removed drive, an offline share, a deleted folder) must
			// not stop the dialog from opening. Before, the failure went into
			// t_succeeded and the dialog returned "cancel" without showing.
		}

		if (t_succeeded && *t_initial_file != NULL)
		{
			t_hresult = t_file_dialog -> SetFileName(*t_initial_file_wstr);
			t_succeeded = SUCCEEDED(t_hresult);
		}

		if (t_succeeded && (p_options & OXTA_OPTION_FOLDER_DIALOG) == 0)
		{
			uint4 t_filter_length, t_filter_count;
			measure_filter(p_filter, t_filter_length, t_filter_count);

			OXTAutoArray<COMDLG_FILTERSPEC> t_filter_spec;
			if (filter_to_spec(*t_filter_wstr, t_filter_count, t_filter_spec))
				t_hresult = t_file_dialog -> SetFileTypes(t_filter_count, t_filter_spec . Ptr());
			else
				t_hresult = E_OUTOFMEMORY;
			t_succeeded = SUCCEEDED(t_hresult);
		}

		if (t_succeeded && (p_options & OXTA_OPTION_FOLDER_DIALOG) == 0)
		{
			t_hresult = t_file_dialog -> SetFileTypeIndex(1);
			t_succeeded = SUCCEEDED(t_hresult);
		}

		if (t_succeeded)
			t_hresult = t_file_dialog -> SetTitle(*t_prompt_wstr);

		if (t_succeeded)
		{
			t_hresult = t_file_dialog -> Show(t_window != NULL ? (HWND)t_window -> handle . window : NULL);
			t_succeeded = SUCCEEDED(t_hresult);
		}

		if (t_succeeded && !OXTStringCreateMutable(0, &t_value))
		{
			t_hresult = E_OUTOFMEMORY;
			t_succeeded = false;
		}

		if ((p_options & OXTA_OPTION_SAVE_DIALOG) == 0)
		{
			IShellItemArray *t_file_items;
			t_file_items = NULL;
			if (t_succeeded)
			{
				t_hresult = t_file_open_dialog -> GetResults(&t_file_items);
				t_succeeded = SUCCEEDED(t_hresult);
			}

			DWORD t_file_item_count;
			if (t_succeeded)
			{
				t_hresult = t_file_items -> GetCount(&t_file_item_count);
				t_succeeded = SUCCEEDED(t_hresult);
			}

			if (t_succeeded)
			{
				for(uint4 t_index = 0; t_index < t_file_item_count && t_succeeded; ++t_index)
				{
					IShellItem *t_file_item;
					t_file_item = NULL;
					if (t_succeeded)
					{
						t_hresult = t_file_items -> GetItemAt(t_index, &t_file_item);
						t_succeeded = SUCCEEDED(t_hresult);
					}

					if (t_succeeded)
					{
						t_hresult = append_shellitem_path_and_release(t_file_item, t_index == 0, *t_value);
						t_succeeded = SUCCEEDED(t_hresult);
					}
				}
			}

			if (t_file_items != NULL)
				t_file_items -> Release();
		}
		else
		{
			IShellItem *t_file_item;
			t_file_item = NULL;
			if (t_succeeded)
			{
				t_hresult = t_file_dialog -> GetResult(&t_file_item);
				t_succeeded = SUCCEEDED(t_hresult);
			}

			if (t_succeeded)
			{
				t_hresult = append_shellitem_path_and_release(t_file_item, true, *t_value);
				t_succeeded = SUCCEEDED(t_hresult);
			}
		}

		t_filter_index = 0;
		if (t_succeeded && (p_options & OXTA_OPTION_FOLDER_DIALOG) == 0)
		{
			UINT t_index;
			t_hresult = t_file_dialog -> GetFileTypeIndex(&t_index);
			t_succeeded = SUCCEEDED(t_hresult);
			if (t_succeeded)
				t_filter_index = (int)t_index;
		}

		if (t_file_dialog != NULL)
			t_file_dialog -> Release();

		if (!t_succeeded)
		{
			t_result = t_hresult;
			if (t_hresult == E_OUTOFMEMORY)
				OXTNoMemoryTellScript();
		}
		else
			t_result = 0;
	}
	else
	{
		OPENFILENAMEW t_open_dialog;
		memset(&t_open_dialog, 0, sizeof(OPENFILENAMEW));
		t_open_dialog . lStructSize = sizeof(OPENFILENAMEW);

		// (The rest of it is null, and so is its end)
		unichar_t t_buffer[MAX_PATH];
		memset(t_buffer, 0, sizeof(t_buffer));
		if (!OXTStringIsEmpty(*t_initial_file))
			OXTStringGetChars(*t_initial_file, OXTRangeMake(0, MAX_PATH - 1), t_buffer);

		t_open_dialog . lpstrFilter = *t_filter_wstr;
		t_open_dialog . nFilterIndex = 1;
		t_open_dialog . lpstrFile = t_buffer;
		t_open_dialog . nMaxFile = MAX_PATH;
		t_open_dialog . lpstrInitialDir = *t_initial_folder_wstr;
		t_open_dialog . lpstrTitle = *t_prompt_wstr;
		t_open_dialog . Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR |
														OFN_LONGNAMES | OFN_PATHMUSTEXIST | OFN_EXPLORER |
														OFN_ENABLEHOOK | OFN_ENABLESIZING;

		if (p_options & OXTA_OPTION_PLURAL)
			t_open_dialog . Flags |= OFN_ALLOWMULTISELECT;

		if (p_options & OXTA_OPTION_SAVE_DIALOG)
			t_open_dialog . Flags |= OFN_OVERWRITEPROMPT;

		t_open_dialog . lpstrFilter = *t_filter_wstr;
		t_open_dialog . lpfnHook = open_dialog_hook;
		t_open_dialog . hwndOwner = t_window != NULL ? (HWND)t_window -> handle . window : NULL;

		if (p_options & OXTA_OPTION_SAVE_DIALOG)
			t_succeeded = GetSaveFileNameW(&t_open_dialog) == TRUE;
		else
		{
			*t_open_dialog . lpstrFile = '\0';
			t_succeeded = GetOpenFileNameW(&t_open_dialog) == TRUE;
		}

		if (!t_succeeded)
			t_result = CommDlgExtendedError();

		// MW-2005-07-26: Try again without the specified filename if it was invalid
		if (t_result == FNERR_INVALIDFILENAME)
		{
			*t_open_dialog . lpstrFile = '\0';
			if (p_options & OXTA_OPTION_SAVE_DIALOG)
				t_succeeded = GetSaveFileNameW(&t_open_dialog) == TRUE;
			else
				t_succeeded = GetOpenFileNameW(&t_open_dialog) == TRUE;

			if (!t_succeeded)
				t_result = CommDlgExtendedError();	
		}

		if (t_result == FNERR_BUFFERTOOSMALL)
			t_succeeded = true;

		if (t_succeeded)
		{
			t_filter_index = t_open_dialog . nFilterIndex;
			if (!build_paths(&t_value))
			{
				t_result = no_memory_for_dialog();
				t_succeeded = false;
			}
		}
	}

	if (t_succeeded)
	{
		if (p_options & OXTA_OPTION_RETURN_FILTER)
		{
			// The filter string has the following format:
			// "<description0>\0<extensions0>\0<description1>\0...\0<extensionsN>\0"
			// so the n'th filter comes after the 2(n - 1)'th null character
			uindex_t t_offset = 0;
			uindex_t t_end;
			for (int i = 2 * (t_filter_index - 1); i > 0; i--)
				if (OXTStringFirstIndexOfChar(p_filter, '\0', t_offset, kOXTStringOptionCompareExact, t_end))
					t_offset = t_end + 1;
			
			if (!OXTStringFirstIndexOfChar(p_filter, '\0', t_offset, kOXTStringOptionCompareExact, t_end))
				t_end = OXTStringGetLength(p_filter);
            
			OXTOrTellScript(OXTStringCopySubstring(p_filter, OXTRangeMakeMinMax(t_offset, t_end), r_result));
		}

		t_result = 0;
		r_value = OXTValueRetain(*t_value);
	}
	else
		r_result = OXTValueRetain(OXTNameGetString(OXTN_cancel));

	waitonbutton();

	return t_result;
}

// The same from the newer form, in which each kind is "<name>|<extension>,<extension>..."
static bool get_new_filter(OXTStringRef *p_types, uint4 p_type_count, OXTStringRef &r_filters)
{
	OXTAutoStringRef t_filters;
	if (!OXTStringCreateMutable(0, &t_filters))
		return false;

	for(uint4 t_type_index = 0; t_type_index < p_type_count; ++t_type_index)
	{
		OXTAutoStringRefArray t_split;
		if (!OXTStringsSplit(p_types[t_type_index], '|', t_split.PtrRef(), t_split.CountRef()))
			return false;

		if (t_split.Count() < 1 || 
			(t_split.Count() == 1 && OXTStringIsEmpty(t_split[0])))
			continue;

		if (t_type_index != 0 && !OXTStringAppendChar(*t_filters, '\0'))
			return false;

		if (!OXTStringAppend(*t_filters, t_split[0]))
			return false;

		if (t_split.Count() < 2)
		{
			if (!OXTStringAppendChars(*t_filters, L"\0*.*", 4))
				return false;
		}
		else
		{
			OXTAutoStringRefArray t_extensions;
			if (!OXTStringsSplit(t_split[1], ',', t_extensions.PtrRef(), t_extensions.CountRef()))
				return false;
			// SN-2014-07-28: [[ Bug 12972 ]] Filters "Tag|" should be understood as "Tag"
			//  and allow all the file types
			if (t_extensions.Count() == 0 || 
					(t_extensions.Count() == 1 && OXTStringIsEmpty(t_extensions[0])))
			{
				if (!OXTStringAppendChars(*t_filters, L"\0*.*", 4))
					return false;
			}
			else
			{
				for (unsigned int i = 0; i < t_extensions.Count(); ++i)
				{
					if (!OXTStringAppendChar(*t_filters, i != 0 ? ';' : '\0') ||
						!OXTStringAppendFormat(*t_filters, "*.%@", t_extensions[i]))
						return false;
				}
			}
		}
	}

	if (OXTStringIsEmpty(*t_filters))
		return OXTStringCreateWithNativeChars((char_t*)"All Files\0*.*\0\0", 15, r_filters);

	return OXTStringAppendChar(*t_filters, '\0') &&
		OXTStringCopy(*t_filters, r_filters);
}

// MW-2005-05-15: New answer file with types call
int OXTA_file_with_types(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef *p_types, uint4 p_type_count, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result)
{
	OXTAutoStringRef t_filters;
	if (!get_new_filter(p_types, p_type_count, &t_filters))
		return no_memory_for_dialog();

	return OXTA_do_file_dialog(p_title == NULL ? kOXTEmptyString : p_title, p_prompt == NULL ? kOXTEmptyString : p_prompt, *t_filters, p_initial, p_options | OXTA_OPTION_RETURN_FILTER, r_value, r_result);
}

// MW-2005-05-15: Updated for new answer command restructuring
int OXTA_file(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef p_filter, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result)
{
	OXTAutoStringRef t_filter;
	if (!getfilter(p_filter, &t_filter))
		return no_memory_for_dialog();
	return OXTA_do_file_dialog(p_title == NULL ? kOXTEmptyString : p_title, p_prompt == NULL ? kOXTEmptyString : p_prompt, *t_filter, p_initial, p_options, r_value, r_result);
}


INT CALLBACK BrowseCallbackProc(HWND hwnd, UINT uMsg, LPARAM lp, LPARAM pData)
{
	char szDir[MAX_PATH];
	switch(uMsg)
	{
	case BFFM_INITIALIZED:
		if (pData)
			// WParam is TRUE since you are passing a path.
			// It would be FALSE if you were passing a pidl.
			SendMessageA(hwnd, BFFM_SETSELECTIONA, TRUE, (LPARAM)pData);
		break;

	case BFFM_SELCHANGED:
		// Set the status window to the currently selected path.
		if (SHGetPathFromIDListA((LPITEMIDLIST) lp ,szDir))
			SendMessageA(hwnd,BFFM_SETSTATUSTEXTA,0,(LPARAM)szDir);
		break;
	}
	return 0;
}

typedef HRESULT (CALLBACK *dll_get_version_t)(DLLVERSIONINFO *p_info);
static unsigned int get_dll_version(const wchar_t *p_dll)
{
	HMODULE t_module;
	t_module = LoadLibraryW(p_dll);
	if (t_module == NULL)
		return 0;

	dll_get_version_t t_get_version;
	t_get_version = (dll_get_version_t)GetProcAddress(t_module, "DllGetVersion");
	if (t_get_version == NULL)
		return 0;

	DLLVERSIONINFO p_info;
	p_info . cbSize = sizeof(DLLVERSIONINFO);
	if (t_get_version(&p_info) != NOERROR)
		return 0;

	FreeLibrary(t_module);

	return p_info . dwMajorVersion * 100 + p_info . dwMinorVersion;
}

// MW-2005-05-15: Updated for new answer command restructuring
int OXTA_folder(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result)
{
	if (OXTOSVersionGetCurrent() >= OXTOSVersionMake(6,0,0))
		return OXTA_file(p_title, p_prompt, nil, p_initial, p_options | OXTA_OPTION_FOLDER_DIALOG, r_value, r_result);

// MW-2005-05-27: We'll use a static (I know bad me) to store the version
//   of the shell dll.
	static int s_shell_version = -1;
	static OXTStringRef s_last_folder = OXTValueRetain(kOXTEmptyString);

	OXTAutoStringRef t_native_filename;

	if (p_initial == NULL)
		t_native_filename = s_last_folder;
	else if (!OXTS_pathfromnative(p_initial, &t_native_filename))
		return no_memory_for_dialog();

	if (s_shell_version == -1)
		s_shell_version = get_dll_version(L"shell32.dll");

	bool sheet = (p_options & OXTA_OPTION_SHEET) != 0;

	BROWSEINFOW bi;
	memset(&bi, 0, sizeof(BROWSEINFOW));

	Window pw;
	pw = OXTModeGetParentWindow();

	if (pw != DNULL)
		bi.hwndOwner = (HWND)pw->handle.window;

	OXTAutoStringRefAsWString t_prompt_wstr;
	OXTAutoStringRefAsWString t_native_filename_wstr;
	if (!t_prompt_wstr.Lock(p_prompt == NULL ? kOXTEmptyString : p_prompt) ||
		!t_native_filename_wstr.Lock(*t_native_filename))
		return no_memory_for_dialog();

	bi.pidlRoot = NULL;
	bi.lpszTitle = *t_prompt_wstr;
	bi.ulFlags = BIF_RETURNONLYFSDIRS;
	if (s_shell_version >= 500)
		bi.ulFlags |= BIF_NEWDIALOGSTYLE;
	if (!OXTStringIsEmpty(*t_native_filename))
	{
		bi . lpfn = BrowseCallbackProc;
		bi . lParam = (LPARAM)*t_native_filename_wstr;
	}
	else
	{
		bi.lpfn = NULL;
		bi.lParam = NULL;
	}
	LPITEMIDLIST lpiil;
	LPMALLOC lpm;
	SHGetMalloc(&lpm);

	DWORD t_error;
	lpiil = SHBrowseForFolderW(&bi);
	if (lpiil == NULL)
	{
		t_error = GetLastError();
	}
	
	// (A path of the shell is never longer)
	unichar_t t_buffer[MAX_PATH];
	if (lpiil != NULL && SHGetPathFromIDListW(lpiil, t_buffer))
	{
		OXTAutoStringRef t_folder;
		if (OXTStringCreateWithWString(t_buffer, &t_folder) &&
			OXTS_pathfromnative(*t_folder, r_value))
			OXTValueAssign(s_last_folder, *t_folder);
		else
			OXTNoMemoryTellScript();
	}
	else
		r_result = OXTValueRetain(OXTNameGetString(OXTN_cancel));

	//  SMR 1880 clear shift and button state
	waitonbutton();

	lpm->Free(lpiil);
	lpm->Release();

	return 0;
}

// MERG-2013-08-18: Updated to allow script access to colorDialogColors
static COLORREF s_colordialogcolors[16];

/* WRAPPER */
/*bool OXTA_folder(bool p_plural, OXTStringRef p_prompt, OXTStringRef p_initial,
 OXTStringRef p_title, bool p_sheet, OXTStringRef &r_value, OXTStringRef &r_result)
{
	const char *t_title = p_title == nil ? "" : OXTStringGetCString(p_title);
	const char *t_prompt = p_prompt == nil ? "" : OXTStringGetCString(p_prompt);
	const char *t_initial = p_initial == nil ? "" : OXTStringGetCString(p_initial);

	uint32_t t_options = 0;
	if (p_plural)
		t_options |= OXTA_OPTION_PLURAL;
	if (p_sheet)
		t_options |= OXTA_OPTION_SHEET;

	OXTExecPoint ep(nil, nil, nil);
	int t_error;
	t_error = OXTA_folder(ep, t_title, t_prompt, t_initial, t_options);
	if (ep.isempty())
		return OXTStringCreateWithCString(OXTcancelstring, r_result);
	else
		return ep.copyasstringref(r_value);
}*/

// MW-2005-05-15: Updated for new answer command restructuring
bool OXTA_color(OXTStringRef p_title, OXTColor p_initial_color, bool p_as_sheet, bool& r_chosen, OXTColor& r_chosen_color)
{
	CHOOSECOLORW chooseclr ;

	memset(&chooseclr, 0, sizeof(CHOOSECOLORW));
	chooseclr.lStructSize = sizeof (CHOOSECOLORW);
	chooseclr.lpCustColors = (LPDWORD)s_colordialogcolors;

	Window t_parent_window;
	t_parent_window = OXTModeGetParentWindow();
	chooseclr.hwndOwner = t_parent_window != NULL ? (HWND)t_parent_window -> handle . window : NULL;

	// OXT-Beyond: open the dialog in its full form, with the spectrum and the
	// red, green and blue fields, not the short form of 48 basic colours and a
	// row of black "Custom colors" that looks as if it can give only a few
	// colours (TerryL, openxtalk.org p=25957, from the Inspector's swatches).
	// The custom colours are unchanged: they are the colorDialogColors.
	chooseclr.Flags = CC_RGBINIT | CC_FULLOPEN;
	chooseclr.rgbResult = RGB(p_initial_color.red >> 8, p_initial_color.green >> 8,
	                          p_initial_color.blue >> 8);

	bool t_success = true;
	if (!ChooseColorW(&chooseclr))
	{
		DWORD err = CommDlgExtendedError();
		r_chosen = false;
	}
	else
	{
		r_chosen = true;
		r_chosen_color.red = GetRValue(chooseclr.rgbResult);
		r_chosen_color.red |= r_chosen_color.red << 8;
		r_chosen_color.green = GetGValue(chooseclr.rgbResult);
		r_chosen_color.green |= r_chosen_color.green << 8;
		r_chosen_color.blue = GetBValue(chooseclr.rgbResult);
		r_chosen_color.blue |= r_chosen_color.blue << 8;
	}

	//  SMR 1880 clear shift and button state
	waitonbutton();

	return t_success;
}

void OXTA_setcolordialogcolors(OXTColor* p_colors, uindex_t p_count)
{
    for(int i = 0; i < 16; i++)
		s_colordialogcolors[i] = RGB(p_colors[i] . red >> 8, p_colors[i] . green >> 8, p_colors[i] . blue >> 8);
}

void OXTA_getcolordialogcolors(OXTColor*& r_colors, uindex_t& r_count)
{
    // (With no memory for them there are none)
    OXTAutoArray<OXTColor> t_list;
    OXTOrTellScript(t_list . New(16));
    
	for(uindex_t i = 0; i < t_list . Size(); i++)
	{
		t_list[i] . red = GetRValue(s_colordialogcolors[i]);
		t_list[i] . green = GetGValue(s_colordialogcolors[i]);
		t_list[i] . blue = GetBValue(s_colordialogcolors[i]);
	}
    
    t_list . Take(r_colors, r_count);
}

int OXTA_ask_file_with_types(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef *p_types, uint4 p_type_count, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result)
{
	OXTAutoStringRef t_filters;
	if (!get_new_filter(p_types, p_type_count, &t_filters))
		return no_memory_for_dialog();

	return OXTA_do_file_dialog(p_title == NULL ? kOXTEmptyString : p_title, p_prompt == NULL ? kOXTEmptyString : p_prompt, *t_filters, p_initial, p_options | OXTA_OPTION_RETURN_FILTER | OXTA_OPTION_SAVE_DIALOG, r_value, r_result);
}

// Mw-2005-06-02: Updated to use new answer file prototype
int OXTA_ask_file(OXTStringRef p_title, OXTStringRef p_prompt, OXTStringRef p_filter, OXTStringRef p_initial, unsigned int p_options, OXTStringRef &r_value, OXTStringRef &r_result)
{
	OXTAutoStringRef t_filters;
	if (!getfilter(p_filter, &t_filters))
		return no_memory_for_dialog();

	return OXTA_do_file_dialog(p_title == NULL ? kOXTEmptyString: p_title, p_prompt == NULL ? kOXTEmptyString : p_prompt, *t_filters, p_initial, p_options | OXTA_OPTION_SAVE_DIALOG, r_value, r_result);
}
