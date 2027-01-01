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
#include "oxtio.h"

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
	OXTNameRef *token;
	uint4 winfolder;
}
sysfolders;

// need to add at least a temp folder and the system folder here
static sysfolders sysfolderlist[] = {
    {&OXTN_desktop, CSIDL_DESKTOP},
    {&OXTN_fonts, CSIDL_FONTS},
    {&OXTN_documents, CSIDL_PERSONAL},
    {&OXTN_start, CSIDL_STARTMENU},
    {&OXTN_system, CSIDL_WINDOWS},
    {&OXTN_home, CSIDL_PROFILE}, //TS-2007-08-20 Added so that "home" gives something useful across all platforms
    {&OXTN_support, CSIDL_APPDATA},
};

bool OXTS_specialfolder_to_csidl(OXTNameRef p_folder, OXTNumberRef& r_csidl)
{
	for (uindex_t i = 0 ; i < ELEMENTS(sysfolderlist) ; i++)
	{
		if (OXTNameIsEqualToCaseless(p_folder, *(sysfolderlist[i].token)))
		{
			return OXTNumberCreateWithUnsignedInteger(sysfolderlist[i].winfolder, r_csidl);
		}
	}
    
	return false;
}

////////////////////////////////////////////////////////////////////////////////

struct OXTMemoryMappedFileHandle: public OXTMemoryFileHandle
{
	OXTMemoryMappedFileHandle(OXTWinSysHandle p_handle, const void *p_buffer, size_t p_length):
		OXTMemoryFileHandle(p_buffer, p_length)
	{
		m_handle = p_handle;
	}

	virtual void Close()
	{
		UnmapViewOfFile(m_buffer);
		CloseHandle((HANDLE)m_handle);
		OXTMemoryFileHandle::Close();
	}

private:
	OXTWinSysHandle m_handle;
};


struct OXTStdioFileHandle: public OXTSystemFileHandle
{
	OXTStdioFileHandle(OXTWinSysHandle p_handle, bool p_is_pipe = false)
	{
		m_handle = p_handle;
		m_is_eof = false;
		m_is_pipe = p_is_pipe;
		m_putback_count = 0;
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
			OXTS_seterrno(GetLastError());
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
			// OXT-Beyond: but not before what was put back is read. The last char
			//   of what a program wrote was lost when it came after a CR.
			uint32_t t_available;
			t_available = 0;
			if (!PeekNamedPipe(m_handle, NULL, 0, NULL, (DWORD *)&t_available, NULL) &&
				m_putback_count == 0)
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

				OXTS_seterrno(GetLastError());
				return false;
			}

			// Copy in the putback chars if any
			uint32_t t_adjust;
			t_adjust = TakePutBack(sptr, p_byte_size);

			uint1 *t_dst_ptr;
			t_dst_ptr = (uint1*)sptr + t_adjust;

			// Calculate how many elements we can read, and how much we need to read
			// to make them.
			uint32_t t_byte_count;
			t_byte_count = OXTU_min((t_available + t_adjust), p_byte_size);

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
						OXTS_seterrno(GetLastError());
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

		if (m_putback_count != 0)
		{
			uint32_t t_adjust;
			t_adjust = TakePutBack(sptr, p_byte_size);
			
			if (!ReadFile(m_handle, (LPVOID)((char *)sptr + t_adjust), (DWORD)p_byte_size - t_adjust, &nread, NULL))
			{
				OXTS_seterrno(GetLastError());
				r_read = (nread + t_adjust);
				return false;
			}
			
			nread += t_adjust;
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
				t_readsize = OXTU_min(t_remaining, 0x00400000);
				
				t_read_success = ReadFile(m_handle, (LPVOID)((char*)sptr + t_offset), t_readsize, &nread, NULL);
				t_offset += nread;
				if (!t_read_success)
				{
					OXTS_seterrno(GetLastError());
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

		GoBackToPutBack();

		if (!WriteFile(m_handle, (LPVOID)p_buffer, (DWORD)p_length,
					   (LPDWORD)&t_written, NULL))
		{
			OXTS_seterrno(GetLastError());
			return false;
		}
		if (t_written != p_length)
			return false;

		return true;
	}

	virtual bool Seek(int64_t p_offset, int p_dir)
	{
		GoBackToPutBack();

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
		GoBackToPutBack();

		if (!SetEndOfFile(m_handle))
			return false;

		return true;
	}

	virtual bool Sync(void)
	{
		GoBackToPutBack();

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
	
	virtual bool EndWriting(void)
	{
		return true;
	}
	
	virtual bool PutBack(char p_char)
	{
		if (m_putback_count == sizeof(m_putback))
			return false;

		m_putback[m_putback_count++] = (byte_t)p_char;

		return true;
	}
	
	virtual int64_t Tell(void)
	{
		GoBackToPutBack();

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
	// Moves what was put back to p_buffer, as much of it as fits, and says how
	// many bytes those were.
	uint32_t TakePutBack(void *p_buffer, uint32_t p_size)
	{
		uint32_t t_count;
		for (t_count = 0; t_count < p_size && m_putback_count > 0; t_count++)
			((byte_t *)p_buffer)[t_count] = m_putback[--m_putback_count];
		return t_count;
	}

	// OXT-Beyond: a file goes back to where what was put back is, so that what
	//   comes next starts there. It did not: "read ... at" began with the char
	//   that was put back, and a write went one char too far.
	void GoBackToPutBack(void)
	{
		if (m_putback_count == 0 || GetFileType(m_handle) != FILE_TYPE_DISK)
			return;

		int64_t t_count;
		t_count = m_putback_count;
		m_putback_count = 0;
		Seek(-t_count, 0);
	}

	OXTWinSysHandle m_handle;
	// OXT-Beyond: what was put back, the byte that is read next last. There was
	//   room for one, and none for a 255, which stood for nothing at all; a
	//   char has as many as four (exec-files.cpp).
	byte_t m_putback[8];
	uint32_t m_putback_count;
	// MW-2012-09-10: [[ Bug 10230 ]] If true, it means this IO handle is a pipe.
	bool m_is_pipe;
	bool m_is_eof;
};

OXTSystemFileHandle *OXTWindowsPipeFileHandleCreate(OXTWinSysHandle p_handle)
{
	return new (nothrow) OXTStdioFileHandle(p_handle, true);
}

////////////////////////////////////////////////////////////////////////////////

Boolean OXTWindowsFiles::CreateFolder(OXTStringRef p_path)
{
	// OXT-Beyond: Windows makes a folder only where a file of an 8.3 name
	// fits in it, in MAX_PATH characters, unless its path has the other
	// form. A path of 248 to 258 characters did not have it.
	OXTAutoStringRef t_nt_path;
	OXTAutoStringRefAsWString t_path_wstr;
	if (!OXTWindowsPathToLongForm(p_path, &t_nt_path, MAX_PATH - 12) ||
		!t_path_wstr.Lock(*t_nt_path))
		return False;

	if (!CreateDirectoryW(*t_path_wstr, NULL))
        return False;

    return True;
}

Boolean OXTWindowsFiles::DeleteFolder(OXTStringRef p_path)
{
	OXTAutoStringRefAsWString t_path_wstr;
	if (!t_path_wstr.Lock(p_path))
		return False;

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

Boolean OXTWindowsFiles::DeleteFile(OXTStringRef p_path)
{
	OXTAutoStringRefAsWString t_path_wstr;
	if (!t_path_wstr.Lock(p_path))
		return False;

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
// relative path is never recycled), which OXTS_resolvepath makes it
bool OXTWindowsFiles::MoveToTrash(OXTStringRef p_native_path)
{
	OXTAutoStringRefAsWString t_path_wstr;
	if (!t_path_wstr.Lock(p_native_path))
		return false;

	// SHFileOperationW takes a list of paths that ends with two NULs
	uindex_t t_length = (uindex_t)wcslen(*t_path_wstr);
	OXTAutoArray<WCHAR> t_from;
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
bool OXTWindowsFiles::RevealInFileManager(OXTStringRef p_native_path)
{
	OXTAutoStringRefAsWString t_path_wstr;
	if (!t_path_wstr.Lock(p_native_path))
		return false;

	// The shell wants backslashes
	uindex_t t_length = (uindex_t)wcslen(*t_path_wstr);
	OXTAutoArray<WCHAR> t_path;
	if (!t_path.New(t_length + 1))
		return false;
	for (uindex_t i = 0; i < t_length; i++)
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

Boolean OXTWindowsFiles::RenameFileOrFolder(OXTStringRef p_old_name, OXTStringRef p_new_name)
{
	OXTAutoStringRefAsWString t_old_wstr, t_new_wstr;
	if (!t_old_wstr.Lock(p_old_name) || !t_new_wstr.Lock(p_new_name))
		return False;

	// The Ex form is used to allow directory renaming across drives.
	// Write-through means this doesn't return until a cross-drive move is complete.
	return MoveFileExW(*t_old_wstr, *t_new_wstr, MOVEFILE_COPY_ALLOWED|MOVEFILE_WRITE_THROUGH);
}

Boolean OXTWindowsFiles::BackupFile(OXTStringRef p_old_name, OXTStringRef p_new_name)
{
    return RenameFileOrFolder(p_old_name, p_new_name);
}

Boolean OXTWindowsFiles::UnbackupFile(OXTStringRef p_old_name, OXTStringRef p_new_name)
{
    return OXTS_rename(p_old_name, p_new_name);
}

Boolean OXTWindowsFiles::CreateAlias(OXTStringRef p_target, OXTStringRef p_alias)
{
	// The shell link and the file it goes to are told of the paths as UTF-16
	// strings. The working directory is the leading components of the path
	OXTAutoStringRefAsWString t_target_wstr, t_alias_wstr, t_working_dir_wstr;
	if (!t_target_wstr.Lock(p_target) || !t_alias_wstr.Lock(p_alias))
		return False;

	uindex_t t_index;
	bool t_has_folder;
	t_has_folder = OXTStringLastIndexOfChar(p_target, '\\', UINDEX_MAX, kOXTStringOptionCompareExact, t_index);
	OXTAutoStringRef t_working_dir;
	if (t_has_folder &&
		(!OXTStringCopySubstring(p_target, OXTRangeMake(0, t_index), &t_working_dir) ||
		 !t_working_dir_wstr.Lock(*t_working_dir)))
		return False;

    HRESULT err;
    IShellLinkW *ISHLNKvar1;
    err = CoCreateInstance(CLSID_ShellLink, NULL,
                           CLSCTX_INPROC_SERVER, IID_IShellLinkW,
                           (void **)&ISHLNKvar1);
    if (SUCCEEDED(err))
    {
        IPersistFile *IPFILEvar1;
        ISHLNKvar1->SetPath(*t_target_wstr);

		if (t_has_folder)
			ISHLNKvar1->SetWorkingDirectory(*t_working_dir_wstr);

		// The shell link itself is an abstract object and needs to be stored to a file
		err = ISHLNKvar1->QueryInterface(IID_IPersistFile, (void **)&IPFILEvar1);
		if (SUCCEEDED(err))
		{
			err = IPFILEvar1->Save(*t_alias_wstr, TRUE);
			IPFILEvar1->Release();
		}

        ISHLNKvar1->Release();
    }
    return SUCCEEDED(err);
}

// NOTE: 'ResolveAlias' returns a standard (not native) path.
Boolean OXTWindowsFiles::ResolveAlias(OXTStringRef p_target, OXTStringRef& r_dest)
{
    OXTAutoStringRef t_resolved_path;

    // Can't do anything if the shortcut doesn't exist
	if (!ResolvePath(p_target, &t_resolved_path))
        return false;

    HRESULT hres;
    IShellLinkW* psl;
    WIN32_FIND_DATAW wfd;
	OXTAutoStringRef t_retrieved_path;

	// The IPersistFile interface expects a UTF-16 string
	OXTAutoStringRefAsWString t_alias_wstr;
	if (!t_alias_wstr.Lock(p_target))
		return false;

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
            hres = ppf->Load(*t_alias_wstr, STGM_READ);
            if (SUCCEEDED(hres))
            {
                hres = psl->Resolve(HWND_DESKTOP, SLR_ANY_MATCH|SLR_NO_UI|SLR_UPDATE);
                if (SUCCEEDED(hres))
                {
					// The returned path cannot be longer than MAX_PATH
					unichar_t t_buffer[MAX_PATH];
					t_buffer[0] = 0;

					hres = psl->GetPath(t_buffer, MAX_PATH, &wfd, SLGP_SHORTPATH);

					// What is the length of the path that was retrieved?
					size_t t_path_len;
					if (FAILED(StringCchLengthW(t_buffer, MAX_PATH, &t_path_len)))
						t_path_len = 0;

					OXTMust(OXTStringCreateWithChars(t_buffer, (uindex_t)t_path_len, &t_retrieved_path));
                }
            }
            ppf->Release();
        }
        psl->Release();
    }
    if (SUCCEEDED(hres))
    {
        // This function needs to return a standard (not native) path
		return OXTS_pathfromnative(*t_retrieved_path, r_dest);
    }
    else
    {
        OXTS_seterrno(GetLastError());
        //return OXTStringCreateWithCString("can't get", r_error);
		OXTScriptResultSet("can't get");
		return false;
    }
}

bool OXTWindowsFiles::GetCurrentFolder(OXTStringRef& r_path)
{
    return OXTS_getcurdir_native(r_path);
}

Boolean OXTWindowsFiles::SetCurrentFolder(OXTStringRef p_path)
{
	OXTAutoStringRefAsWString t_path_wstr;
	if (!t_path_wstr.Lock(p_path))
		return false;

    if (!SetCurrentDirectoryW(*t_path_wstr))
        return False;

    return True;
}

// NOTE: 'GetStandardFolder' returns a native path.
Boolean OXTWindowsFiles::GetStandardFolder(OXTNameRef p_type, OXTStringRef& r_folder)
{
    bool t_wasfound = false;
    OXTAutoNumberRef t_special_folder;
    OXTAutoStringRef t_native_path;
    if (OXTNameIsEqualToCaseless(p_type, OXTN_temporary))
    {
        OXTAutoArray<unichar_t> t_buffer;
        uindex_t t_length;
        t_length = GetTempPathW(0, NULL);

        if (t_length != 0)
        {
            if (!t_buffer.New(t_length))
                return false;
            t_length = GetTempPathW(t_length, t_buffer.Ptr());
            if (t_length != 0)
            {
                if (!OXTStringCreateWithChars(t_buffer.Ptr(), t_length, &t_native_path))
                    return false;
                t_wasfound = true;
            }
        }
    }
    else if (OXTNameIsEqualToCaseless(p_type, OXTN_engine)
             || OXTNameIsEqualToCaseless(p_type, OXTN_resources))
    {
        OXTAutoStringRef t_engine_folder;
        uindex_t t_last_slash;

        if (!OXTStringLastIndexOfChar(OXTStartupGetEnginePath(), '/', UINDEX_MAX, kOXTStringOptionCompareExact, t_last_slash))
            t_last_slash = OXTStringGetLength(OXTStartupGetEnginePath());

        OXTAutoStringRef t_livecode_path;
        if (!OXTStringCopySubstring(OXTStartupGetEnginePath(), OXTRangeMake(0, t_last_slash), &t_livecode_path))
            return False;

        if (!PathToNative(*t_livecode_path, &t_native_path))
            return False;

        t_wasfound = true;

    }
    else if (OXTStringIsEqualToCString(OXTNameGetString(p_type), "downloads",
                                      kOXTStringOptionCompareCaseless))
    {
        // OXT-Beyond: the user's downloads folder, as on the web, Mac
        // and Linux, wherever the user moved it. It was empty.
        PWSTR t_known_path = NULL;
        if (SHGetKnownFolderPath(OXT_FOLDERID_Downloads, 0, NULL, &t_known_path) == S_OK &&
            t_known_path != NULL)
        {
            if (!OXTStringCreateWithWString((const unichar_t *)t_known_path, &t_native_path))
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
		if (OXTNumberParseUnicodeChars(OXTStringGetCharPtr(OXTNameGetString(p_type)), OXTStringGetLength(OXTNameGetString(p_type)), &t_special_folder) ||
            OXTS_specialfolder_to_csidl(p_type, &t_special_folder))
        {
            t_wasfound = true;

			PIDLIST_ABSOLUTE ppidl;
			HRESULT hResult = SHGetFolderLocation(NULL, OXTNumberFetchAsInteger(*t_special_folder), NULL, 0, &ppidl);
			if (hResult != S_OK)
				t_wasfound = false;

			// The SHGetPathFromIDList function won't return paths > MAX_PATH
			OXTAutoArray<unichar_t> t_buffer;
			if (t_wasfound && !t_buffer.New(MAX_PATH))
				return false;

			if (t_wasfound && !SHGetPathFromIDListW(ppidl, t_buffer.Ptr()))
				t_wasfound = false;

			// Get the length of the returned path
			size_t t_pathlen;
			if (t_wasfound && StringCchLengthW(t_buffer.Ptr(), t_buffer.Size(), &t_pathlen) != S_OK)
				return false;

			// Path was successfully retrieved
			if (t_wasfound && !OXTStringCreateWithChars(t_buffer.Ptr(), (uindex_t)t_pathlen, &t_native_path))
				return false;
        }
    }
    if (t_wasfound)
    {            
        // OK-2009-01-28: [[Bug 7452]]
        // And call the function to expand the path - if cannot convert to a longfile path,
        // we should return what we already had!
		if (!LongFilePath(*t_native_path, r_folder))
			return OXTStringCopy(*t_native_path, r_folder);

		return true;
    }
    else
    {
        r_folder = OXTValueRetain(kOXTEmptyString);
        return true;
    }
}

real8 OXTWindowsFiles::GetFreeDiskSpace()
{
	// OXT-Beyond: 0 when Windows cannot tell, as when the disk of the current
	//   folder is gone. It was made of whatever was in memory here.
	DWORD sc = 0, bs = 0, fc = 0, tc = 0;
	GetDiskFreeSpace(NULL, &sc, &bs, &fc, &tc);
	return ((real8)bs * (real8)sc * (real8)fc);
}

Boolean OXTWindowsFiles::GetDevices(OXTStringRef& r_devices)
{
	r_devices = OXTValueRetain(kOXTEmptyString);
	return true;
}

Boolean OXTWindowsFiles::GetDrives(OXTStringRef& r_drives)
{
	OXTAutoListRef t_list;
	OXTAutoBlock<char_t> t_buffer;
	DWORD maxsize = GetLogicalDriveStringsA(0, NULL);
	if (!t_buffer . Allocate(maxsize) || !OXTListCreateMutable('\n', &t_list))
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
	return OXTListAppendNativeChars(*t_list, *t_buffer, dptr - 1 - *t_buffer) &&
		OXTListCopyAsString(*t_list, r_drives);
}

Boolean OXTWindowsFiles::FileExists(OXTStringRef p_path)
{
    return OXTS_path_exists(p_path, True);
}

Boolean OXTWindowsFiles::FolderExists(OXTStringRef p_path)
{
    return OXTS_path_exists(p_path, False);
}

Boolean OXTWindowsFiles::FileNotAccessible(OXTStringRef p_path)
{
    OXTAutoStringRefAsWString t_path_wstr;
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

Boolean OXTWindowsFiles::ChangePermissions(OXTStringRef p_path, uint2 p_mask)
{
	OXTAutoStringRefAsWString t_path_wstr;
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

uint2 OXTWindowsFiles::UMask(uint2 p_mask)
{
    return _umask(p_mask);
}

IO_handle OXTWindowsFiles::OpenFile(OXTStringRef p_path, intenum_t p_mode, Boolean p_map)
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
    //  OXTStdioFileHandler could not be created.
    bool t_close_file_handler = false;

	// SN-2015-02-26: [[ Bug 14612 ]] Also process the device path
	//  translation when using <open file>
	OXTAutoStringRef t_devicepath;
	if (!OXTWindowsPathToDevice(p_path, &t_devicepath))
		return NULL;

	// Is this a device path?
	if (OXTStringBeginsWithCString(*t_devicepath, (const char_t*)"\\\\.\\", kOXTStringOptionCompareExact))
	{
		t_device = true;

		// Is this a path to a serial port?
		if (OXTStringBeginsWithCString(*t_devicepath, (const char_t*)"\\\\.\\COM", kOXTStringOptionCompareCaseless))
			t_serial_device = true;
    }

	if (p_mode == kOXTOpenFileModeRead)
	{
		omode = GENERIC_READ;
		createmode = OPEN_EXISTING;
	}
    if (p_mode== kOXTOpenFileModeWrite || p_mode == kOXTOpenFileModeCreate)
	{
		omode = GENERIC_WRITE;
		createmode = CREATE_ALWAYS;
	}

	// SN-2014-05-02 [[ Bug 12061 ]] Can't test app on Android
	// Issue when reading the deployed file when deploying to Linux/Android
	if (p_mode == kOXTOpenFileModeCreate)
		omode |= GENERIC_READ;
	if (p_mode == kOXTOpenFileModeUpdate)
		omode = GENERIC_WRITE | GENERIC_READ;
	if (p_mode == kOXTOpenFileModeAppend)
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

	OXTAutoStringRefAsWString t_path_wstr;
	if (!t_path_wstr.Lock(*t_devicepath))
		return NULL;

	t_file_handle = CreateFileW(*t_path_wstr, omode, sharemode, NULL,
						 createmode, fa, NULL);

	if (t_file_handle == INVALID_HANDLE_VALUE)
	{
		return NULL;
	}

	if (t_serial_device)
	{
		OXTAutoStringRefAsWString t_serial_wstr;
		DCB dcb;
		dcb . DCBlength = sizeof(DCB);
		if (!t_serial_wstr.Lock(OXTFilesFileSettings() . serial_control) || !GetCommState(t_file_handle, &dcb) || !BuildCommDCBW(*t_serial_wstr, &dcb)
				|| !SetCommState(t_file_handle, &dcb))
		{
			OXTS_seterrno(GetLastError());
			CloseHandle(t_file_handle);
			OXTScriptResultSet("SetCommState error");
			return NULL;
		}
		COMMTIMEOUTS timeout;         //set timeout to prevent blocking
		memset(&timeout, 0, sizeof(COMMTIMEOUTS));
		timeout.ReadIntervalTimeout = MAXDWORD;
		timeout.WriteTotalTimeoutConstant = 2000;
		if (!SetCommTimeouts(t_file_handle, (LPCOMMTIMEOUTS)&timeout))
		{
			OXTS_seterrno(GetLastError());
			CloseHandle(t_file_handle);
			OXTScriptResultSet("SetCommTimeouts error");
			return NULL;
		}
		p_map = False;
	}

	if (p_map && (omode == GENERIC_READ)) //if memory map file
	{
		OXTWinSysHandle t_file_mapped_handle = 
			(OXTWinSysHandle)CreateFileMappingA(t_file_handle, NULL, PAGE_READONLY,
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
				t_handle = new (nothrow) OXTStdioFileHandle((OXTWinSysHandle)t_file_handle);
                t_close_file_handler = t_handle == NULL;
			}
			else
			{
				t_handle = new (nothrow) OXTMemoryMappedFileHandle(t_file_mapped_handle, t_buffer, (size_t)t_size.QuadPart);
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
			t_handle = new (nothrow) OXTStdioFileHandle((OXTWinSysHandle)t_file_handle);
            t_close_file_handler = t_handle == NULL;
        }
	}
	else
    {
		t_handle = new (nothrow) OXTStdioFileHandle((OXTWinSysHandle)t_file_handle);
        t_close_file_handler = t_handle == NULL;
    }

    // SN-2015-04-13: [[ Bug 14696 ]] We close the Windows file handle in
    //  case we did not successfully create an OXTStdioFileHandle.
    if (t_close_file_handler)
        CloseHandle(t_file_handle);

	return t_handle;
}

IO_handle OXTWindowsFiles::OpenFd(uint32_t p_fd, intenum_t p_mode)
{
	IO_handle t_stdio_handle;
	HANDLE t_handle;

	// No need to open p_fd, as on Windows only STD_INPUT_HANDLE, STD_OUTPUT_HANDLE 
	// and STD_ERROR_HANDLE can be processed by GetStdHandle
	t_handle = GetStdHandle(p_fd);  

	if (t_handle == INVALID_HANDLE_VALUE)
		return nil;

	// Since we can only have an STD fd, we know we have a pipe.
	t_stdio_handle = new (nothrow) OXTStdioFileHandle((OXTWinSysHandle)t_handle, true);

	return t_stdio_handle;
}

IO_handle OXTWindowsFiles::OpenDevice(OXTStringRef p_path, intenum_t p_mode)
{
	// For Windows, the path is used to determine whether a file or a device is being opened
	// SN-2015-02-16: [[ Bug 14612 ]] <open file "COM:"> should do the same as
	//  <open device "COM:">, so no difference in the path
	//  translation must exist between OXTWindowsDesktop::OpenDevice
	//  and OXTWindowsDesktop::OpenFile
	return OpenFile(p_path, p_mode, True);
}

// NOTE: 'GetTemporaryFileName' returns a non-native path.
bool OXTWindowsFiles::GetTemporaryFileName(OXTStringRef& r_tmp_name)
{
    OXTAutoStringRef t_path;
    OXTAutoStringRef t_stdpath;
    OXTAutoStringRef t_long_path;
    OXTAutoMallocPointer<unichar_t> t_fname;

    // _wtempnam numbers its names from the same start in every process,
    // and only checks that the file isn't there yet, so two processes
    // asking at the same time got the same name. The process id in the
    // prefix keeps the names of processes running together apart.
    //
    // (_tempnam has only the letters of the system's code page. The folder
    // of a user whose name has others, a Polish or Japanese one on an English
    // Windows, was not found by it, and the name was one in the root of the
    // disk, where a user may make no file.)
    unichar_t t_prefix[32];
    StringCchPrintfW(t_prefix, sizeof(t_prefix) / sizeof(t_prefix[0]), L"tmp%lx_",
                     (unsigned long)GetCurrentProcessId());
    t_fname = _wtempnam(L"\\tmp", t_prefix);
    if (*t_fname == nil)
    {
        r_tmp_name = OXTValueRetain(kOXTEmptyString);
        return true;
    }

    const unichar_t *t_ptr = wcsrchr(*t_fname, '\\');
    size_t t_length = t_ptr == nil ? wcslen(*t_fname) : t_ptr - *t_fname;

    if (!OXTStringCreateWithChars(*t_fname, (uindex_t)t_length, &t_path) ||
        !OXTS_pathfromnative(*t_path, &t_stdpath) ||
        !LongFilePath(*t_stdpath, &t_long_path))
	{
		r_tmp_name = OXTValueRetain(kOXTEmptyString);
        return true;
	}

    if (t_ptr == nil)
	{
		r_tmp_name = OXTValueRetain(*t_long_path);
		return true;
	}

    OXTAutoStringRef t_file;
    return OXTStringCreateWithWString(t_ptr + 1, &t_file) &&
        OXTStringFormat(r_tmp_name, "%@/%@", *t_long_path, *t_file);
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

bool OXTWindowsFiles::ListFolderEntries(OXTStringRef p_folder, OXTSystemListFolderEntriesCallback p_callback, void *x_context)
{
    WIN32_FIND_DATAW data;
    HANDLE ffh;            //find file handle

    OXTAutoStringRef t_dir_native;
    OXTAutoStringRef t_search_path;

	// The search is done in the current directory
	if (p_folder == nil)
	{
		if (!OXTS_getcurdir_native(&t_dir_native))
			return false;
	}
	else
		&t_dir_native = OXTValueRetain (p_folder);

	// Search strings need to have a wild-card added
	if (OXTStringGetCharAtIndex(*t_dir_native, OXTStringGetLength(*t_dir_native) - 1) == '\\')
	{
		if (!OXTStringFormat(&t_search_path, "%@*", *t_dir_native))
			return false;
	}
	else
	{
		if (!OXTStringFormat(&t_search_path, "%@\\*", *t_dir_native))
			return false;
	}

	// Iterate through the contents of the directory
	OXTAutoStringRefAsWString t_search_wstr;
	if (!t_search_wstr.Lock(*t_search_path))
		return false;
	ffh = FindFirstFileW(*t_search_wstr, &data);
	if (ffh == INVALID_HANDLE_VALUE)
	{
		return false;
	}

	bool t_success = true;
	do
	{
		// Don't list the current directory
		if (lstrcmpiW(data.cFileName, L".") == 0)
			continue;

		// Retrieve as many of the file attributes as Windows supports
		// The OXTSystemFolderEntry::name field is a C string :-(
		// It's actually an array of wchar, so it allows unicode characters...
		OXTSystemFolderEntry t_entry;

		OXTAutoStringRef t_unicode_name;
		t_success = OXTStringCreateWithChars(data.cFileName, (uindex_t)wcslen(data.cFileName), &t_unicode_name);
		if (!t_success)
			break;
		t_entry.name = *t_unicode_name;		// OXTStringRef is now in use to handle the unicode chars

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
		t_success = p_callback(x_context, &t_entry);
	}
	while (t_success && FindNextFileW(ffh, &data));
	FindClose(ffh);

	return t_success;
}

bool OXTWindowsFiles::DescribeFolderEntry(OXTStringRef p_name, const OXTSystemFolderEntry& p_entry, OXTStringRef& r_details)
{
	return OXTStringFormat(r_details,
						  "%@,%I64d,,%llu,%llu,%llu,,,,%03o,",
						  p_name,
						  p_entry . data_size,
						  (unsigned long long)p_entry . creation_time,
						  (unsigned long long)p_entry . modification_time,
						  (unsigned long long)p_entry . access_time,
						  p_entry . permissions);
}

bool OXTWindowsFiles::PathToNative(OXTStringRef p_path, OXTStringRef& r_native)
{
	return OXTWindowsPathToNative(p_path, r_native);
}

bool OXTWindowsFiles::PathFromNative(OXTStringRef p_native, OXTStringRef& r_livecode_path)
{
	return OXTWindowsPathFromNative(p_native, r_livecode_path);
}

bool OXTWindowsFiles::ResolvePath(OXTStringRef p_path, OXTStringRef& r_resolved_path)
{
	// Parameters for OXTSystemInterface functions are always native paths
	return ResolveNativePath(p_path, r_resolved_path);
}

bool OXTWindowsFiles::ResolveNativePath(OXTStringRef p_path, OXTStringRef& r_resolved_path)
{
	return OXTWindowsPathResolve(p_path, r_resolved_path);
}

bool OXTWindowsFiles::LongFilePath(OXTStringRef p_path, OXTStringRef& r_long_path)
{
	// The path given to longfilepath can't be already resolved - as it remains the same
	// for UNIX-based OS, resolving it's not done in the OXTS_* function like usual
	OXTAutoStringRef t_resolved_path;
	if (!ResolveNativePath(p_path, &t_resolved_path))
		return false;

	OXTAutoStringRefAsWString t_short_wstr;
	if (!t_short_wstr.Lock(*t_resolved_path))
		return false;

	// Retrieve the length of the long file name
	DWORD t_length;
	t_length = GetLongPathNameW(*t_short_wstr, NULL, 0);

	if (t_length == 0)
	{
		OXTS_seterrno(GetLastError());
		return false;
	}

	OXTAutoArray<unichar_t> t_buffer;
	if (!t_buffer.New(t_length))
		return false;

	DWORD t_result;
	t_result = GetLongPathNameW(*t_short_wstr, t_buffer.Ptr(), t_buffer.Size());

	// Check that the path was successfully copied
	if (t_result == 0 || t_result >= t_length)
	{
		OXTS_seterrno(GetLastError());
		return false;
	}

	// The new way the longpath is built leaves the terminating backslash
	char t_bdag = (char)t_buffer[t_result - 1];
	if (t_buffer[t_result - 1] == '\\')
		--t_result;

	return OXTStringCreateWithChars(t_buffer.Ptr(), t_result, r_long_path);
}

bool OXTWindowsFiles::ShortFilePath(OXTStringRef p_path, OXTStringRef& r_short_path)
{
	// The path given to shortfilepath can't be already resolved - as it remains the same
	// for UNIX-based OS, resolving it's not done in the OXTS_* function like usual
	OXTAutoStringRef t_resolved_path;
	if (!ResolveNativePath(p_path, &t_resolved_path))
		return false;

	OXTAutoStringRefAsWString t_long_wstr;
	if (!t_long_wstr.Lock(*t_resolved_path))
		return false;

	// How long is the short path?
	DWORD t_length;
	t_length = GetShortPathNameW(*t_long_wstr, NULL, 0);

	if (t_length == 0)
	{
		OXTS_seterrno(GetLastError());
		return false;
	}

	OXTAutoArray<unichar_t> t_buffer;
	if (!t_buffer.New(t_length))
		return false;

	DWORD t_result;
	t_result = GetShortPathNameW(*t_long_wstr, t_buffer.Ptr(), t_buffer.Size());

	if (t_result == 0 || t_result >= t_length)
	{
		OXTS_seterrno(GetLastError());
		return false;
	}

	return OXTStringCreateWithChars(t_buffer.Ptr(), t_result, r_short_path);
}

////////////////////////////////////////////////////////////////////////////////
