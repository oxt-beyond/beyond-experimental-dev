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

// The files and folders of Windows. (These were in dskw32.cpp.)

#include "prefix.h"

// SHParseDisplayName and SHOpenFolderAndSelectItems, for "show <path> in
// explorer"
#include <shlobj.h>

#ifdef DeleteFile
#undef DeleteFile
#endif // DeleteFile

#include "globdefs.h"
#include "parsedef.h"
#include "filedefs.h"
#include "objdefs.h"
#include "mcio.h"

#include "exec.h"
#include "files-settings.h"
#include "globals.h"
#include "scriptresult.h"
#include "startup.h"
#include "osspec.h"
#include "util.h"
#include "variable.h"

#include "dskw32files.h"
#include "dskw32path.h"

#include <sys/stat.h>
#include <io.h>
#include <strsafe.h>

////////////////////////////////////////////////////////////////////////////////

#define DEFINE_GUID_(name, l, w1, w2, b1, b2, b3, b4, b5, b6, b7, b8) \
        EXTERN_C const GUID DECLSPEC_SELECTANY name \
                = { l, w1, w2, { b1, b2,  b3,  b4,  b5,  b6,  b7,  b8 } }
// OXT-Beyond: FOLDERID_Downloads {374DE290-123F-4565-9164-39C4925E467B},
// the user's downloads folder (specialFolderPath("downloads")), which has
// no CSIDL
DEFINE_GUID_(OXT_FOLDERID_Downloads, 0x374de290, 0x123f, 0x4565, 0x91, 0x64, 0x39, 0xc4, 0x92, 0x5e, 0x46, 0x7b);

typedef struct
{
	MCNameRef *token;
	uint4 winfolder;
}
sysfolders;

// need to add at least a temp folder and the system folder here
static sysfolders sysfolderlist[] = {
    {&MCN_desktop, CSIDL_DESKTOP},
    {&MCN_fonts, CSIDL_FONTS},
    {&MCN_documents, CSIDL_PERSONAL},
    {&MCN_start, CSIDL_STARTMENU},
    {&MCN_system, CSIDL_WINDOWS},
    {&MCN_home, CSIDL_PROFILE}, //TS-2007-08-20 Added so that "home" gives something useful across all platforms
    {&MCN_support, CSIDL_APPDATA},
};

bool MCS_specialfolder_to_csidl(MCNameRef p_folder, MCNumberRef& r_csidl)
{
	for (uindex_t i = 0 ; i < ELEMENTS(sysfolderlist) ; i++)
	{
		if (MCNameIsEqualToCaseless(p_folder, *(sysfolderlist[i].token)))
		{
			return MCNumberCreateWithUnsignedInteger(sysfolderlist[i].winfolder, r_csidl);
		}
	}
    
	return false;
}

////////////////////////////////////////////////////////////////////////////////

struct MCMemoryMappedFileHandle: public MCMemoryFileHandle
{
	MCMemoryMappedFileHandle(MCWinSysHandle p_handle, const void *p_buffer, size_t p_length):
		MCMemoryFileHandle(p_buffer, p_length)
	{
		m_handle = p_handle;
	}

	virtual void Close()
	{
		/* UNCHECKED */ UnmapViewOfFile(m_buffer);
		CloseHandle((HANDLE)m_handle);
		MCMemoryFileHandle::Close();
	}

private:
	MCWinSysHandle m_handle;
};


struct MCStdioFileHandle: public MCSystemFileHandle
{
	MCStdioFileHandle(MCWinSysHandle p_handle, bool p_is_pipe = false)
	{
		m_handle = p_handle;
		m_is_eof = false;
		m_is_pipe = p_is_pipe;
		m_putback = -1;
	}

	virtual void Close(void)
	{
		CloseHandle(m_handle);
		delete this;
	}
	
    virtual bool IsExhausted(void)
	{
		return m_is_eof;
	}
	
	virtual bool Read(void *p_buffer, uint32_t p_byte_size, uint32_t& r_read)
	{
		LPVOID sptr = p_buffer;
		DWORD nread;
		Boolean result = False;
		IO_stat istat = IO_NORMAL;
		
		if (m_handle == 0)
		{
			MCS_seterrno(GetLastError());
			r_read = 0;
			return false;
		}
		
		// If this is named pipe, handle things differently -- we first peek to see how
		// much is available to read.
		// MW-2012-09-10: [[ Bug 10230 ]] If this stream is a pipe then handle that case.
		if (m_is_pipe)
		{
			// See how much data is available - if this fails then return eof or an error
			// depending on 'GetLastError()'.
			uint32_t t_available;
			if (!PeekNamedPipe(m_handle, NULL, 0, NULL, (DWORD *)&t_available, NULL))
			{
				r_read = 0;

				DWORD t_error;
				t_error = GetLastError();
				if (t_error == ERROR_HANDLE_EOF || t_error == ERROR_BROKEN_PIPE)
				{
					m_is_eof = true;
					return false;
				}

				m_is_eof = false;

				MCS_seterrno(GetLastError());
				return false;
			}

			// Adjust for putback
			int32_t t_adjust;
			t_adjust = 0;
			if (m_putback != -1)
				t_adjust = 1;

			// Calculate how many elements we can read, and how much we need to read
			// to make them.
			uint32_t t_byte_count;
			t_byte_count = MCU_min((t_available + t_adjust), p_byte_size);

			// Copy in the putback char if any
			uint1 *t_dst_ptr;
			t_dst_ptr = (uint1*)sptr;
			if (m_putback != -1)
			{
				*t_dst_ptr++ = (uint1)m_putback;
				m_putback = -1;
			}

			// Now read all the data we can - here we check for EOF also.
			uint32_t t_amount_read;
			IO_stat t_stat;
			t_stat = IO_NORMAL;
			t_amount_read = 0;
			if (t_byte_count - t_adjust > 0)
				if (!ReadFile(m_handle, (LPVOID)t_dst_ptr, t_byte_count - t_adjust, (DWORD *)&t_amount_read, NULL))
				{
					if (GetLastError() == ERROR_HANDLE_EOF)
					{
						t_stat = IO_EOF;
					}
					else
					{
						MCS_seterrno(GetLastError());
						t_stat = IO_ERROR;
					}
				}

			// Return the number of bytes that were read.
			r_read = (t_amount_read + t_adjust);

			if (t_stat == IO_EOF)
			{
				m_is_eof = true;
				return false;
			}

			m_is_eof = false;

			if (t_stat != IO_NORMAL)
				return false;

			return true;
		}

		if (m_putback != -1)
		{
			*((uint1 *)sptr) = (uint1)m_putback;
			m_putback = -1;
			
			if (!ReadFile(m_handle, (LPVOID)((char *)sptr + 1), (DWORD)p_byte_size - 1, &nread, NULL))
			{
				MCS_seterrno(GetLastError());
				r_read = (nread + 1);
				return false;
			}
			
			nread += 1;
		}
		else
		{
			// The Win32 ReadFile call has an annoying limitation - it cannot read more
			// than 64MB in each call. Just in case there are additional circumstances
			// that lower it further, perform the read 4MB at a tile.
			BOOL t_read_success;
			DWORD t_offset, t_remaining;
			t_read_success = TRUE;
			t_offset = 0;
			t_remaining = p_byte_size;
			while (t_read_success && t_remaining > 0)
			{
				// Only read up to 4MB at a time.
				DWORD t_readsize;
				t_readsize = MCU_min(t_remaining, 0x00400000);
				
				t_read_success = ReadFile(m_handle, (LPVOID)((char*)sptr + t_offset), t_readsize, &nread, NULL);
				t_offset += nread;
				if (!t_read_success)
				{
					MCS_seterrno(GetLastError());
					r_read = t_offset;
					return false;
				}
				
				// SN-2014-08-11: [[ Bug 13145 ]] If ReadFile can't read more, but no error is triggered, we should stop here,
				//  but return true. The new imageLoader reads buffer by buffer, and doesn't expect and error when reading the
				//  the last buffer (which might ask for more than remaining in the file).
				// IM-2015-03-17: [[ Bug 14960 ]] GetLastError is only meaningful if ReadFile fails. A return value of TRUE
				//  with 0 bytes read is used to indicate EOF for synchronous file handles.
				if (nread == 0)
				{
					r_read = t_offset;
					m_is_eof = true;
					return true;
				}

				t_remaining -= nread;
			}
			nread = t_offset;
		}

		if (nread < p_byte_size)
		{
			r_read = nread;
			m_is_eof = true;
			return false;
		}
 
		m_is_eof = false;
		r_read = nread;
		return true;
	}

	virtual bool Write(const void *p_buffer, uint32_t p_length)
	{
		uint32_t t_written;
		if (this == IO_stdin)
			return true; // Shouldn't it return false???

		if (m_handle == NULL)
			return false;

		if (!WriteFile(m_handle, (LPVOID)p_buffer, (DWORD)p_length,
					   (LPDWORD)&t_written, NULL))
		{
			MCS_seterrno(GetLastError());
			return false;
		}
		if (t_written != p_length)
			return false;

		return true;
	}

	virtual bool Seek(int64_t p_offset, int p_dir)
	{
		LONG high_offset;
		high_offset = (LONG)(p_offset >> 32);
		DWORD fp;

		fp = SetFilePointer(m_handle, (LONG)(p_offset & 0xFFFFFFFF),
			&high_offset, p_dir > 0 ? FILE_BEGIN : (p_dir < 0 ? FILE_END : FILE_CURRENT));

		if (fp == INVALID_SET_FILE_POINTER && GetLastError() != NO_ERROR)
			return false;

		return true;
	}
	
	virtual bool Truncate(void)
	{
		if (!SetEndOfFile(m_handle))
			return false;

		return true;
	}

	virtual bool Sync(void)
	{
		//get the current file position pointer
		LONG fph;
		fph = 0;
		DWORD fp = SetFilePointer(m_handle, 0, &fph, FILE_CURRENT);
		if (fp == INVALID_SET_FILE_POINTER && GetLastError() != NO_ERROR)
			return false;
		DWORD nfp = SetFilePointer(m_handle, fp, &fph, FILE_BEGIN);
		if (nfp == INVALID_SET_FILE_POINTER && GetLastError() != NO_ERROR)
			return false;
		
		return true;
	}

	virtual bool Flush(void)
	{
		// SN-2014-06-16 
		// FileFlushBuffer returns non-zero on success
		// (which is the opposite of NO_ERROR
		if (FlushFileBuffers(m_handle) == 0)
			return false;

		return true;
	}
	
	virtual bool PutBack(char p_char)
	{
		if (m_putback != -1)
			return false;
			
		m_putback = p_char;
		
		return true;
	}
	
	virtual int64_t Tell(void)
	{
		DWORD low;
		LONG high;
		high = 0;
		low = SetFilePointer(m_handle, 0, &high, FILE_CURRENT);
		return low | ((int64_t)high << 32);
	}
	
	virtual void *GetFilePointer(void)
	{
		return m_handle;
	}

	virtual uint64_t GetFileSize(void)
	{
		DWORD t_high_word, t_low_word;
		t_low_word = ::GetFileSize(m_handle, &t_high_word);
		if (t_low_word != INVALID_FILE_SIZE || GetLastError() == NO_ERROR)
			return (int64_t)t_low_word | (int64_t)t_high_word << 32;

		return 0;
	}
    
    virtual bool TakeBuffer(void*& r_buffer, size_t& r_length)
	{
		return false;
	}

private:
	MCWinSysHandle m_handle;
	int m_putback;
	// MW-2012-09-10: [[ Bug 10230 ]] If true, it means this IO handle is a pipe.
	bool m_is_pipe;
	bool m_is_eof;
};

MCSystemFileHandle *MCWindowsPipeFileHandleCreate(MCWinSysHandle p_handle)
{
	return new (nothrow) MCStdioFileHandle(p_handle, true);
}

////////////////////////////////////////////////////////////////////////////////

Boolean MCWindowsFiles::CreateFolder(MCStringRef p_path)
{
	// OXT-Beyond: Windows makes a folder only where a file of an 8.3 name
	// fits in it, in MAX_PATH characters, unless its path has the other
	// form. A path of 248 to 258 characters did not have it.
	MCAutoStringRef t_nt_path;
	MCWindowsPathToLongForm(p_path, &t_nt_path, MAX_PATH - 12);

	MCAutoStringRefAsWString t_path_wstr;
	/* UNCHECKED */ t_path_wstr.Lock(*t_nt_path);

	if (!CreateDirectoryW(*t_path_wstr, NULL))
        return False;

    return True;
}

Boolean MCWindowsFiles::DeleteFolder(MCStringRef p_path)
{
	MCAutoStringRefAsWString t_path_wstr;
	/* UNCHECKED */ t_path_wstr.Lock(p_path);

    if (!RemoveDirectoryW(*t_path_wstr))
        return False;

    return True;
}

//	/* LEGACY */ virtual bool DeleteFile(const char *p_path)
//    {
//        Boolean done = remove(p_path) == 0;
//        if (!done)
//        { // bug in NT serving: can't delete full path from current dir
//            char dir[PATH_MAX];
//            GetCurrentDirectoryA(PATH_MAX, dir);
//            if (p[0] == '\\' && p[1] == '\\' && dir[0] == '\\' && dir[1] == '\\')
//            {
//                SetCurrentDirectoryA("C:\\");
//                done = remove(p_path) == 0;
//                SetCurrentDirectoryA(dir);
//            }
//        }
//        return done;
//    }

Boolean MCWindowsFiles::DeleteFile(MCStringRef p_path)
{
	MCAutoStringRefAsWString t_path_wstr;
	/* UNCHECKED */ t_path_wstr.Lock(p_path);

	return DeleteFileW(*t_path_wstr);
}

// OXT-Beyond: "move file <path> to trash" (from HyperXTalk, Emily-
// Elizabeth Howard, #538): the file or folder goes to the Recycle Bin,
// as Explorer's Delete does. The shell deletes a file for good, with
// no Recycle Bin to put it in (a network drive, a USB stick some
// Windows versions do not recycle on, one too big for the bin), unless
// it is asked to warn first: with FOF_WANTNUKEWARNING it asks the user
// before anything is deleted for good, so the command never deletes
// for good without the user's say. The path must be a whole one (a
// relative path is never recycled), which MCS_resolvepath makes it
bool MCWindowsFiles::MoveToTrash(MCStringRef p_native_path)
{
	MCAutoStringRefAsWString t_path_wstr;
	if (!t_path_wstr.Lock(p_native_path))
		return false;

	// SHFileOperationW takes a list of paths that ends with two NULs
	size_t t_length = wcslen(*t_path_wstr);
	MCAutoArray<WCHAR> t_from;
	if (!t_from.New(t_length + 2))
		return false;
	memcpy(t_from.Ptr(), *t_path_wstr, t_length * sizeof(WCHAR));
	t_from[t_length] = L'\0';
	t_from[t_length + 1] = L'\0';

	SHFILEOPSTRUCTW t_operation = {};
	t_operation.wFunc = FO_DELETE;
	t_operation.pFrom = t_from.Ptr();
	t_operation.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING |
		FOF_NOERRORUI | FOF_SILENT;
	int t_result = SHFileOperationW(&t_operation);
	return t_result == 0 && !t_operation.fAnyOperationsAborted;
}

// OXT-Beyond: "show <path> in explorer" (or "in finder"; from
// HyperXTalk, Emily-Elizabeth Howard, #539): Explorer opens the folder
// that holds the file or folder, with it selected
bool MCWindowsFiles::RevealInFileManager(MCStringRef p_native_path)
{
	MCAutoStringRefAsWString t_path_wstr;
	if (!t_path_wstr.Lock(p_native_path))
		return false;

	// The shell wants backslashes
	size_t t_length = wcslen(*t_path_wstr);
	MCAutoArray<WCHAR> t_path;
	if (!t_path.New(t_length + 1))
		return false;
	for (size_t i = 0; i < t_length; i++)
		t_path[i] = (*t_path_wstr)[i] == L'/' ? L'\\' : (*t_path_wstr)[i];
	t_path[t_length] = L'\0';

	// The engine's thread has COM (OleInitialize, for drag and drop);
	// this makes sure of it where it might not, and undoes only its own
	HRESULT t_com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);

	bool t_shown = false;
	PIDLIST_ABSOLUTE t_item = nullptr;
	SFGAOF t_attributes = 0;
	if (SUCCEEDED(SHParseDisplayName(t_path.Ptr(), nullptr, &t_item, 0, &t_attributes)))
	{
		t_shown = SUCCEEDED(SHOpenFolderAndSelectItems(t_item, 0, nullptr, 0));
		CoTaskMemFree(t_item);
	}

	if (SUCCEEDED(t_com))
		CoUninitialize();
	return t_shown;
}

Boolean MCWindowsFiles::RenameFileOrFolder(MCStringRef p_old_name, MCStringRef p_new_name)
{
	MCAutoStringRefAsWString t_old_wstr, t_new_wstr;
	/* UNCHECKED */ t_old_wstr.Lock(p_old_name);
	/* UNCHECKED */ t_new_wstr.Lock(p_new_name);

	// The Ex form is used to allow directory renaming across drives.
	// Write-through means this doesn't return until a cross-drive move is complete.
	return MoveFileExW(*t_old_wstr, *t_new_wstr, MOVEFILE_COPY_ALLOWED|MOVEFILE_WRITE_THROUGH);
}

Boolean MCWindowsFiles::BackupFile(MCStringRef p_old_name, MCStringRef p_new_name)
{
    return RenameFileOrFolder(p_old_name, p_new_name);
}

Boolean MCWindowsFiles::UnbackupFile(MCStringRef p_old_name, MCStringRef p_new_name)
{
    return MCS_rename(p_old_name, p_new_name);
}

Boolean MCWindowsFiles::CreateAlias(MCStringRef p_target, MCStringRef p_alias)
{
    HRESULT err;
    IShellLinkW *ISHLNKvar1;
    err = CoCreateInstance(CLSID_ShellLink, NULL,
                           CLSCTX_INPROC_SERVER, IID_IShellLinkW,
                           (void **)&ISHLNKvar1);
    if (SUCCEEDED(err))
    {
        IPersistFile *IPFILEvar1;
		MCAutoStringRefAsWString t_target_wstr;
		/* UNCHECKED */ t_target_wstr.Lock(p_target);

        ISHLNKvar1->SetPath(*t_target_wstr);

		// Set the working directory to the leading components of the path
		uindex_t t_index;
		if (MCStringLastIndexOfChar(p_target, '\\', UINDEX_MAX, kMCStringOptionCompareExact, t_index))
		{
			MCAutoStringRef t_working_dir;
			MCAutoStringRefAsWString t_working_dir_wstr;
			/* UNCHECKED */ MCStringCopySubstring(p_target, MCRangeMake(0, t_index), &t_working_dir);
			/* UNCHECKED */ t_working_dir_wstr.Lock(*t_working_dir);

			ISHLNKvar1->SetWorkingDirectory(*t_working_dir_wstr);
		}

		// The shell link itself is an abstract object and needs to be stored to a file
		err = ISHLNKvar1->QueryInterface(IID_IPersistFile, (void **)&IPFILEvar1);
		if (SUCCEEDED(err))
		{
			// The IPersistFile interface expects a UTF-16 string
			MCAutoStringRefAsWString t_alias_wstr;
			/* UNCHECKED */ t_alias_wstr.Lock(p_alias);

			err = IPFILEvar1->Save(*t_alias_wstr, TRUE);
		}

        ISHLNKvar1->Release();
    }
    return SUCCEEDED(err);
}

// NOTE: 'ResolveAlias' returns a standard (not native) path.
Boolean MCWindowsFiles::ResolveAlias(MCStringRef p_target, MCStringRef& r_dest)
{
    MCAutoStringRef t_resolved_path;

    // Can't do anything if the shortcut doesn't exist
	if (!ResolvePath(p_target, &t_resolved_path))
        return false;

    HRESULT hres;
    IShellLinkW* psl;
    WIN32_FIND_DATAW wfd;
	MCAutoStringRef t_retrieved_path;

	// Create the shell link object
    hres = CoCreateInstance(CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER,
                            IID_IShellLinkW, (void **) &psl);

    if (SUCCEEDED(hres))
    {
		// The contents of this link need to be loaded from the shortcut file           
		IPersistFile* ppf;
        hres = psl->QueryInterface(IID_IPersistFile, (void **)&ppf);
        if (SUCCEEDED(hres))
        {
			// The IPersistFile interface expects a UTF-16 string
			MCAutoStringRefAsWString t_alias_wstr;
			/* UNCHECKED */ t_alias_wstr.Lock(p_target);

            hres = ppf->Load(*t_alias_wstr, STGM_READ);
            if (SUCCEEDED(hres))
            {
                hres = psl->Resolve(HWND_DESKTOP, SLR_ANY_MATCH|SLR_NO_UI|SLR_UPDATE);
                if (SUCCEEDED(hres))
                {
					// The returned path cannot be longer than MAX_PATH
					MCAutoArray<unichar_t> t_buffer;
					/* UNCHECKED */ t_buffer.New(MAX_PATH);

					hres = psl->GetPath(t_buffer.Ptr(), t_buffer.Size(), &wfd, SLGP_SHORTPATH);

					// What is the length of the path that was retrieved?
					size_t t_path_len;
					/* UNCHECKED */ StringCchLengthW(t_buffer.Ptr(), t_buffer.Size(), &t_path_len);

					/* UNCHECKED */ MCStringCreateWithChars(t_buffer.Ptr(), t_path_len, &t_retrieved_path);
                }
            }
            ppf->Release();
        }
        psl->Release();
    }
    if (SUCCEEDED(hres))
    {
        // This function needs to return a standard (not native) path
		return MCS_pathfromnative(*t_retrieved_path, r_dest);
    }
    else
    {
        MCS_seterrno(GetLastError());
        //return MCStringCreateWithCString("can't get", r_error);
		MCScriptResultSet("can't get");
		return false;
    }
}

bool MCWindowsFiles::GetCurrentFolder(MCStringRef& r_path)
{
    return MCS_getcurdir_native(r_path);
}

Boolean MCWindowsFiles::SetCurrentFolder(MCStringRef p_path)
{
	MCAutoStringRefAsWString t_path_wstr;
	if (!t_path_wstr.Lock(p_path))
		return false;

    if (!SetCurrentDirectoryW(*t_path_wstr))
        return False;

    return True;
}

// NOTE: 'GetStandardFolder' returns a native path.
Boolean MCWindowsFiles::GetStandardFolder(MCNameRef p_type, MCStringRef& r_folder)
{
    bool t_wasfound = false;
    MCAutoNumberRef t_special_folder;
    MCAutoStringRef t_native_path;
    if (MCNameIsEqualToCaseless(p_type, MCN_temporary))
    {
        MCAutoArray<unichar_t> t_buffer;
        uindex_t t_length;
        t_length = GetTempPathW(0, NULL);

        if (t_length != 0)
        {
            if (!t_buffer.New(t_length))
                return false;
            t_length = GetTempPathW(t_length, t_buffer.Ptr());
            if (t_length != 0)
            {
                if (!MCStringCreateWithChars(t_buffer.Ptr(), t_length, &t_native_path))
                    return false;
                t_wasfound = true;
            }
        }
    }
    else if (MCNameIsEqualToCaseless(p_type, MCN_engine)
             || MCNameIsEqualToCaseless(p_type, MCN_resources))
    {
        MCAutoStringRef t_engine_folder;
        uindex_t t_last_slash;

        if (!MCStringLastIndexOfChar(MCStartupGetEnginePath(), '/', UINDEX_MAX, kMCStringOptionCompareExact, t_last_slash))
            t_last_slash = MCStringGetLength(MCStartupGetEnginePath());

        MCAutoStringRef t_livecode_path;
        if (!MCStringCopySubstring(MCStartupGetEnginePath(), MCRangeMake(0, t_last_slash), &t_livecode_path))
            return False;

        if (!PathToNative(*t_livecode_path, &t_native_path))
            return False;

        t_wasfound = true;

    }
    else if (MCStringIsEqualToCString(MCNameGetString(p_type), "downloads",
                                      kMCStringOptionCompareCaseless))
    {
        // OXT-Beyond: the user's downloads folder, as on the web, Mac
        // and Linux, wherever the user moved it. It was empty.
        PWSTR t_known_path = NULL;
        if (SHGetKnownFolderPath(OXT_FOLDERID_Downloads, 0, NULL, &t_known_path) == S_OK &&
            t_known_path != NULL)
        {
            if (!MCStringCreateWithWString((const unichar_t *)t_known_path, &t_native_path))
            {
                CoTaskMemFree(t_known_path);
                return false;
            }
            t_wasfound = true;
        }
        if (t_known_path != NULL)
            CoTaskMemFree(t_known_path);
    }
    else
    {
		if (MCNumberParseUnicodeChars(MCStringGetCharPtr(MCNameGetString(p_type)), MCStringGetLength(MCNameGetString(p_type)), &t_special_folder) ||
            MCS_specialfolder_to_csidl(p_type, &t_special_folder))
        {
            t_wasfound = true;

			PIDLIST_ABSOLUTE ppidl;
			HRESULT hResult = SHGetFolderLocation(NULL, MCNumberFetchAsInteger(*t_special_folder), NULL, 0, &ppidl);
			if (hResult != S_OK)
				t_wasfound = false;

			// The SHGetPathFromIDList function won't return paths > MAX_PATH
			MCAutoArray<unichar_t> t_buffer;
			if (t_wasfound && !t_buffer.New(MAX_PATH))
				return false;

			if (t_wasfound && !SHGetPathFromIDListW(ppidl, t_buffer.Ptr()))
				t_wasfound = false;

			// Get the length of the returned path
			size_t t_pathlen;
			if (t_wasfound && StringCchLengthW(t_buffer.Ptr(), t_buffer.Size(), &t_pathlen) != S_OK)
				return false;

			// Path was successfully retrieved
			if (t_wasfound && !MCStringCreateWithChars(t_buffer.Ptr(), t_pathlen, &t_native_path))
				return false;
        }
    }
    if (t_wasfound)
    {            
        // OK-2009-01-28: [[Bug 7452]]
        // And call the function to expand the path - if cannot convert to a longfile path,
        // we should return what we already had!
		if (!LongFilePath(*t_native_path, r_folder))
			return MCStringCopy(*t_native_path, r_folder);

		return true;
    }
    else
    {
        r_folder = MCValueRetain(kMCEmptyString);
        return true;
    }
}

real8 MCWindowsFiles::GetFreeDiskSpace()
{
	// OXT-Beyond: 0 when Windows cannot tell, as when the disk of the current
	//   folder is gone. It was made of whatever was in memory here.
	DWORD sc = 0, bs = 0, fc = 0, tc = 0;
	GetDiskFreeSpace(NULL, &sc, &bs, &fc, &tc);
	return ((real8)bs * (real8)sc * (real8)fc);
}

Boolean MCWindowsFiles::GetDevices(MCStringRef& r_devices)
{
	r_devices = MCValueRetain(kMCEmptyString);
	return true;
}

Boolean MCWindowsFiles::GetDrives(MCStringRef& r_drives)
{
	MCAutoListRef t_list;
	MCAutoBlock<char_t> t_buffer;
	DWORD maxsize = GetLogicalDriveStringsA(0, NULL);
	if (!t_buffer . Allocate(maxsize) || !MCListCreateMutable('\n', &t_list))
		return false;

	char_t *sptr = *t_buffer;
	char_t *dptr = sptr;
	GetLogicalDriveStringsA(maxsize, (LPSTR)sptr);
	while (True)
	{
		if (*sptr == '\\')
			sptr++;
		else
		{
			*dptr = *sptr++;
			if (*dptr++ == '\0')
				if (*sptr == '\0')
					break;
				else
					*(dptr - 1) = '\n';
		}
	}
	return MCListAppendNativeChars(*t_list, *t_buffer, dptr - 1 - *t_buffer) &&
		MCListCopyAsString(*t_list, r_drives);
}

Boolean MCWindowsFiles::FileExists(MCStringRef p_path)
{
    return MCS_path_exists(p_path, True);
}

Boolean MCWindowsFiles::FolderExists(MCStringRef p_path)
{
    return MCS_path_exists(p_path, False);
}

Boolean MCWindowsFiles::FileNotAccessible(MCStringRef p_path)
{
    MCAutoStringRefAsWString t_path_wstr;
	if (!t_path_wstr.Lock(p_path))
		return False;

	DWORD t_result;
	t_result = GetFileAttributesW(*t_path_wstr);

	if (t_result == INVALID_FILE_ATTRIBUTES)
		return False;

	// If the file is a directory or read-only it isn't accessible
	if (t_result & FILE_ATTRIBUTE_DIRECTORY)
		return True;
	if (t_result & FILE_ATTRIBUTE_READONLY)
		return True;

	// File passed our checks
	return False;
}

Boolean MCWindowsFiles::ChangePermissions(MCStringRef p_path, uint2 p_mask)
{
	MCAutoStringRefAsWString t_path_wstr;
	if (!t_path_wstr.Lock(p_path))
		return False;

	// Get the current file attributes
	DWORD t_attrib;
	t_attrib = GetFileAttributesW(*t_path_wstr);

	if (t_attrib == INVALID_FILE_ATTRIBUTES)
		return False;

	// The POSIX security model is an extremely poor fit for the WinNT security model...
	// If any of the "write" bits are set, make the file writable. Read/execute are always allowed
	if (p_mask & 0222)
	{
		t_attrib &= ~FILE_ATTRIBUTE_READONLY;

		// If all attributes have been cleared, it should be set to "normal"
		if (t_attrib == 0)
			t_attrib = FILE_ATTRIBUTE_NORMAL;
	}
	else
	{
		// The "normal" attribute needs to be cleared if it is set
		t_attrib &= ~FILE_ATTRIBUTE_NORMAL;
		t_attrib |= FILE_ATTRIBUTE_READONLY;
	}

	// Update the attributes
	return SetFileAttributesW(*t_path_wstr, t_attrib);
}

uint2 MCWindowsFiles::UMask(uint2 p_mask)
{
    return _umask(p_mask);
}

IO_handle MCWindowsFiles::OpenFile(MCStringRef p_path, intenum_t p_mode, Boolean p_map)
{
	Boolean appendmode = False;
	DWORD omode = 0;		//file open mode
	DWORD createmode = OPEN_ALWAYS;
	DWORD fa = FILE_ATTRIBUTE_NORMAL; //file flags & attribute
	HANDLE t_file_handle = NULL;
	IO_handle t_handle;
	t_handle = nil;

	bool t_device = false;
	bool t_serial_device = false;
    // SN-2015-04-13: [[ Bug 14696 ]] Close the file handler in case our
    //  MCStdioFileHandler could not be created.
    bool t_close_file_handler = false;

	// SN-2015-02-26: [[ Bug 14612 ]] Also process the device path
	//  translation when using <open file>
	MCAutoStringRef t_devicepath;
	if (!MCWindowsPathToDevice(p_path, &t_devicepath))
		return NULL;

	// Is this a device path?
	if (MCStringBeginsWithCString(*t_devicepath, (const char_t*)"\\\\.\\", kMCStringOptionCompareExact))
	{
		t_device = true;

		// Is this a path to a serial port?
		if (MCStringBeginsWithCString(*t_devicepath, (const char_t*)"\\\\.\\COM", kMCStringOptionCompareCaseless))
			t_serial_device = true;
    }

	if (p_mode == kMCOpenFileModeRead)
	{
		omode = GENERIC_READ;
		createmode = OPEN_EXISTING;
	}
    if (p_mode== kMCOpenFileModeWrite || p_mode == kMCOpenFileModeCreate)
	{
		omode = GENERIC_WRITE;
		createmode = CREATE_ALWAYS;
	}

	// SN-2014-05-02 [[ Bug 12061 ]] Can't test app on Android
	// Issue when reading the deployed file when deploying to Linux/Android
	if (p_mode == kMCOpenFileModeCreate)
		omode |= GENERIC_READ;
	if (p_mode == kMCOpenFileModeUpdate)
		omode = GENERIC_WRITE | GENERIC_READ;
	if (p_mode == kMCOpenFileModeAppend)
	{
		omode = GENERIC_WRITE;
		appendmode = True;
	}

	DWORD sharemode;
	if (t_device)
	{
		createmode = OPEN_EXISTING;
		sharemode = 0;
	}
	else
		sharemode = FILE_SHARE_READ | FILE_SHARE_WRITE;

	MCAutoStringRefAsWString t_path_wstr;
	/* UNCHECKED */ t_path_wstr.Lock(*t_devicepath);

	t_file_handle = CreateFileW(*t_path_wstr, omode, sharemode, NULL,
						 createmode, fa, NULL);

	if (t_file_handle == INVALID_HANDLE_VALUE)
	{
		return NULL;
	}

	if (t_serial_device)
	{
		MCAutoStringRefAsWString t_serial_wstr;
		/* UNCHECKED */ t_serial_wstr.Lock(MCFilesFileSettings() . serial_control);

		DCB dcb;
		dcb . DCBlength = sizeof(DCB);
		if (!GetCommState(t_file_handle, &dcb) || !BuildCommDCBW(*t_serial_wstr, &dcb)
				|| !SetCommState(t_file_handle, &dcb))
		{
			MCS_seterrno(GetLastError());
			CloseHandle(t_file_handle);
			MCScriptResultSet("SetCommState error");
			return NULL;
		}
		COMMTIMEOUTS timeout;         //set timeout to prevent blocking
		memset(&timeout, 0, sizeof(COMMTIMEOUTS));
		timeout.ReadIntervalTimeout = MAXDWORD;
		timeout.WriteTotalTimeoutConstant = 2000;
		if (!SetCommTimeouts(t_file_handle, (LPCOMMTIMEOUTS)&timeout))
		{
			MCS_seterrno(GetLastError());
			CloseHandle(t_file_handle);
			MCScriptResultSet("SetCommTimeouts error");
			return NULL;
		}
		p_map = False;
	}

	if (p_map && (omode == GENERIC_READ)) //if memory map file
	{
		MCWinSysHandle t_file_mapped_handle = 
			(MCWinSysHandle)CreateFileMappingA(t_file_handle, NULL, PAGE_READONLY,
													0, 0, NULL);

		if (t_file_mapped_handle != NULL)
		{
			// OXT-Beyond: the whole of the size, not its low 32 bits, with
			// which a file of 5 GB ended after its first 0.7 GB. (The
			// 32-bit engine has no room to map one of 4 GB or more.)
			LARGE_INTEGER t_size;
			char *t_buffer = NULL;
			if (GetFileSizeEx(t_file_handle, &t_size))
				t_buffer = (char*)MapViewOfFile(t_file_mapped_handle,
												FILE_MAP_READ, 0, 0, 0);

			// SN-2015-03-02: [[ Bug 14696 ]] If the file is too large,
			//  the file mapping won't work, and a normal file handler
			//  should be used.
			if (t_buffer == NULL)
			{
				CloseHandle(t_file_mapped_handle);
				t_handle = new (nothrow) MCStdioFileHandle((MCWinSysHandle)t_file_handle);
                t_close_file_handler = t_handle == NULL;
			}
			else
			{
				t_handle = new (nothrow) MCMemoryMappedFileHandle(t_file_mapped_handle, t_buffer, (size_t)t_size.QuadPart);
                // SN-2015-04-13: [[ Bug 14696 ]] We don't want to leave a
                //  file handler open in case the memory mapped file could
                //  not be allocated. We always close the normal file handle
                if (t_handle == NULL)
                    CloseHandle(t_file_mapped_handle);
                t_close_file_handler = true;
			}
		}
		// SN-2014-11-27: [[ Bug 14110 ]] A StdioFileHandle should be created if the file mapping failed
		// (for empty files for instance).
		else
        {
			t_handle = new (nothrow) MCStdioFileHandle((MCWinSysHandle)t_file_handle);
            t_close_file_handler = t_handle == NULL;
        }
	}
	else
    {
		t_handle = new (nothrow) MCStdioFileHandle((MCWinSysHandle)t_file_handle);
        t_close_file_handler = t_handle == NULL;
    }

    // SN-2015-04-13: [[ Bug 14696 ]] We close the Windows file handle in
    //  case we did not successfully create an MCStdioFileHandle.
    if (t_close_file_handler)
        CloseHandle(t_file_handle);

	return t_handle;
}

IO_handle MCWindowsFiles::OpenFd(uint32_t p_fd, intenum_t p_mode)
{
	IO_handle t_stdio_handle;
	HANDLE t_handle;

	// No need to open p_fd, as on Windows only STD_INPUT_HANDLE, STD_OUTPUT_HANDLE 
	// and STD_ERROR_HANDLE can be processed by GetStdHandle
	t_handle = GetStdHandle(p_fd);  

	if (t_handle == INVALID_HANDLE_VALUE)
		return nil;

	// Since we can only have an STD fd, we know we have a pipe.
	t_stdio_handle = new (nothrow) MCStdioFileHandle((MCWinSysHandle)t_handle, true);

	return t_stdio_handle;
}

IO_handle MCWindowsFiles::OpenDevice(MCStringRef p_path, intenum_t p_mode)
{
	// For Windows, the path is used to determine whether a file or a device is being opened
	// SN-2015-02-16: [[ Bug 14612 ]] <open file "COM:"> should do the same as
	//  <open device "COM:">, so no difference in the path
	//  translation must exist between MCWindowsDesktop::OpenDevice
	//  and MCWindowsDesktop::OpenFile
	return OpenFile(p_path, p_mode, True);
}

// NOTE: 'GetTemporaryFileName' returns a non-native path.
bool MCWindowsFiles::GetTemporaryFileName(MCStringRef& r_tmp_name)
{
    MCAutoStringRef t_path;
    MCAutoStringRef t_stdpath;
    MCAutoStringRef t_long_path;
    MCAutoMallocPointer<char> t_fname;

    // _tempnam numbers its names from the same start in every process,
    // and only checks that the file isn't there yet, so two processes
    // asking at the same time got the same name. The process id in the
    // prefix keeps the names of processes running together apart.
    char t_prefix[32];
    snprintf(t_prefix, sizeof(t_prefix), "tmp%lx_", (unsigned long)GetCurrentProcessId());
    t_fname = _tempnam("\\tmp", t_prefix);
    if (*t_fname == nil)
    {
        r_tmp_name = MCValueRetain(kMCEmptyString);
        return true;
    }
    uindex_t t_length;

    const char *t_ptr = strrchr(*t_fname, '\\');
    if (t_ptr == nil)
        t_length = strlen(*t_fname);
    else
        t_length = t_ptr - *t_fname;

    if (!MCStringCreateWithNativeChars((const char_t*)*t_fname, t_length, &t_path) ||
        !MCS_pathfromnative(*t_path, &t_stdpath) ||
        !LongFilePath(*t_stdpath, &t_long_path))
	{
		r_tmp_name = MCValueRetain(kMCEmptyString);
        return true;
	}

    if (t_ptr == nil)
	{
		r_tmp_name = MCValueRetain(*t_long_path);
		return true;
	}

    MCAutoStringRef t_tmp_name;
    if (!MCStringMutableCopy(*t_long_path, &t_tmp_name) ||
		!MCStringAppendFormat(*t_tmp_name, "/%s", t_ptr + 1))
		return false;

	MCStringCopy(*t_tmp_name, r_tmp_name);
	return true;
}

// Utility function: converts FILETIME to a Unix time
static uint64_t FiletimeToUnix(const FILETIME& ft)
{
	// Assemble the FILETIME into a 64-bit integer
	uint64_t u64;
	u64 = (uint64_t(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;

	// Number of 100ns intervals between 1601-01-01 and 1970-01-01
	// (according to Microsoft; they don't say which calendar...)
	u64 -= 116444736000000000ULL;

	// Convert from 100ns intervals into seconds
	u64 /= 10000000;

	return u64;
}

bool MCWindowsFiles::ListFolderEntries(MCStringRef p_folder, MCSystemListFolderEntriesCallback p_callback, void *x_context)
{
    WIN32_FIND_DATAW data;
    HANDLE ffh;            //find file handle

    MCAutoStringRef t_dir_native;
    MCAutoStringRef t_search_path;

	// The search is done in the current directory
	if (p_folder == nil)
		MCS_getcurdir_native(&t_dir_native);
	else
		&t_dir_native = MCValueRetain (p_folder);

	// Search strings need to have a wild-card added
	if (MCStringGetCharAtIndex(*t_dir_native, MCStringGetLength(*t_dir_native) - 1) == '\\')
	{
		/* UNCHECKED */ MCStringFormat(&t_search_path, "%@*", *t_dir_native);
	}
	else
	{
		/* UNCHECKED */ MCStringFormat(&t_search_path, "%@\\*", *t_dir_native);
	}

	// Iterate through the contents of the directory
	MCAutoStringRefAsWString t_search_wstr;
	if (!t_search_wstr.Lock(*t_search_path))
		return false;
	ffh = FindFirstFileW(*t_search_wstr, &data);
	if (ffh == INVALID_HANDLE_VALUE)
	{
		return false;
	}

	do
	{
		// Don't list the current directory
		if (lstrcmpiW(data.cFileName, L".") == 0)
			continue;

		// Retrieve as many of the file attributes as Windows supports
		// The MCSystemFolderEntry::name field is a C string :-(
		// It's actually an array of wchar, so it allows unicode characters...
		MCSystemFolderEntry t_entry;

		MCStringRef t_unicode_name;

        if (data.cFileName && MCStringCreateWithChars(data.cFileName, wcslen(data.cFileName), t_unicode_name))
			t_entry.name = t_unicode_name;		// MCStringRef is now in use to handle the unicode chars
		else
            t_entry.name = kMCEmptyString;

		t_entry.data_size = (uint64_t(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
		t_entry.resource_size = 0;			// Doesn't exist
		t_entry.creation_time = FiletimeToUnix(data.ftCreationTime);
		t_entry.modification_time = FiletimeToUnix(data.ftLastWriteTime);
		t_entry.access_time = FiletimeToUnix(data.ftLastAccessTime);
		t_entry.backup_time = 0;			// Doesn't exist
		t_entry.user_id = 0;				// Exists but is incompatible
		t_entry.group_id = 0;				// Exists but is incompatible
		t_entry.permissions = 0555;			// All files support read/write for all
		t_entry.file_creator = 0;			// Doesn't exist
		t_entry.file_type = 0;				// Doesn't exist
		t_entry.is_folder = data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY;

		// Fix-up the permissions if write access is permitted
		if (!(data.dwFileAttributes & FILE_ATTRIBUTE_READONLY))
			t_entry.permissions |= 0222;

		// Hand the structure to the callback
		p_callback(x_context, &t_entry);

		MCValueRelease(t_unicode_name);
	}
	while (FindNextFileW(ffh, &data));
	FindClose(ffh);

	return true;
}

bool MCWindowsFiles::PathToNative(MCStringRef p_path, MCStringRef& r_native)
{
	return MCWindowsPathToNative(p_path, r_native);
}

bool MCWindowsFiles::PathFromNative(MCStringRef p_native, MCStringRef& r_livecode_path)
{
	return MCWindowsPathFromNative(p_native, r_livecode_path);
}

bool MCWindowsFiles::ResolvePath(MCStringRef p_path, MCStringRef& r_resolved_path)
{
	// Parameters for MCSystemInterface functions are always native paths
	return ResolveNativePath(p_path, r_resolved_path);
}

bool MCWindowsFiles::ResolveNativePath(MCStringRef p_path, MCStringRef& r_resolved_path)
{
	return MCWindowsPathResolve(p_path, r_resolved_path);
}

bool MCWindowsFiles::LongFilePath(MCStringRef p_path, MCStringRef& r_long_path)
{
	// The path given to longfilepath can't be already resolved - as it remains the same
	// for UNIX-based OS, resolving it's not done in the MCS_* function like usual
	MCAutoStringRef t_resolved_path;
	if (!ResolveNativePath(p_path, &t_resolved_path))
		return false;

	MCAutoStringRefAsWString t_short_wstr;
	if (!t_short_wstr.Lock(*t_resolved_path))
		return false;

	// Retrieve the length of the long file name
	DWORD t_length;
	t_length = GetLongPathNameW(*t_short_wstr, NULL, 0);

	if (t_length == 0)
	{
		MCS_seterrno(GetLastError());
		return false;
	}

	MCAutoArray<unichar_t> t_buffer;
	if (!t_buffer.New(t_length))
		return false;

	DWORD t_result;
	t_result = GetLongPathNameW(*t_short_wstr, t_buffer.Ptr(), t_buffer.Size());

	// Check that the path was successfully copied
	if (t_result == 0 || t_result >= t_length)
	{
		MCS_seterrno(GetLastError());
		return false;
	}

	// The new way the longpath is built leaves the terminating backslash
	char t_bdag = (char)t_buffer[t_result - 1];
	if (t_buffer[t_result - 1] == '\\')
		--t_result;

	return MCStringCreateWithChars(t_buffer.Ptr(), t_result, r_long_path);
}

bool MCWindowsFiles::ShortFilePath(MCStringRef p_path, MCStringRef& r_short_path)
{
	// The path given to shortfilepath can't be already resolved - as it remains the same
	// for UNIX-based OS, resolving it's not done in the MCS_* function like usual
	MCAutoStringRef t_resolved_path;
	if (!ResolveNativePath(p_path, &t_resolved_path))
		return false;

	MCAutoStringRefAsWString t_long_wstr;
	if (!t_long_wstr.Lock(*t_resolved_path))
		return false;

	// How long is the short path?
	DWORD t_length;
	t_length = GetShortPathNameW(*t_long_wstr, NULL, 0);

	if (t_length == 0)
	{
		MCS_seterrno(GetLastError());
		return false;
	}

	MCAutoArray<unichar_t> t_buffer;
	if (!t_buffer.New(t_length))
		return false;

	DWORD t_result;
	t_result = GetShortPathNameW(*t_long_wstr, t_buffer.Ptr(), t_buffer.Size());

	if (t_result == 0 || t_result >= t_length)
	{
		MCS_seterrno(GetLastError());
		return false;
	}

	return MCStringCreateWithChars(t_buffer.Ptr(), t_result, r_short_path);
}

////////////////////////////////////////////////////////////////////////////////
